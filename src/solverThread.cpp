#include "atlantis/solverThread.hpp"

#include <fstream>
#include <fznparser/parser.hpp>
#include <utility>

#include "atlantis/exceptions/exceptions.hpp"
#include "atlantis/fznBackend.hpp"
#include "atlantis/invariantgraph/fznInvariantGraph.hpp"
#include "atlantis/logging/logger.hpp"
#include "atlantis/propagation/solver.hpp"
#include "atlantis/search/annealing/annealer.hpp"
#include "atlantis/search/annealing/annealingScheduleFactory.hpp"
#include "atlantis/search/assignment.hpp"
#include "atlantis/search/metaheuristic.hpp"
#include "atlantis/search/neighborhoods/neighborhoodCombinator.hpp"
#include "atlantis/search/randomProvider.hpp"
#include "atlantis/search/savedAssignment.hpp"
#include "atlantis/search/searchController.hpp"
#include "atlantis/search/searchProcedure.hpp"
#include "atlantis/types.hpp"

namespace atlantis {

SolverThread::SolverThread(FznBackend& backend, const size_t threadId)
    : SolverThread(backend.invariantGraph(), backend.outputVarNodes(),
                   backend.problemType(), backend.annealingScheduleFactory(),
                   threadId, backend.threadController(), backend.searchType(),
                   backend.seed(), backend.timelimit(), backend.shouldStop()) {}

SolverThread::SolverThread(
    const std::shared_ptr<const invariantgraph::FznInvariantGraph>&
        invariantGraph,
    std::vector<std::shared_ptr<invariantgraph::VarNode>>&& outputVarNodes,
    const fznparser::ProblemType problemType,
    const std::shared_ptr<const search::AnnealingScheduleFactory>&
        annealingScheduleFactory,
    const size_t threadId,
    const std::shared_ptr<search::ThreadController>& controller,
    const search::SearchType searchType, const std::uint_fast32_t seed,
    const std::optional<std::chrono::milliseconds> timeLimit,
    const std::shared_ptr<const bool>& shouldStop)
    : _invariantGraph(invariantGraph),
      _outputVarNodeIds(std::move(outputVarNodes)),
      _annealingScheduleFactory(annealingScheduleFactory),
      _problemType(problemType),
      _threadId(threadId),
      _threadController(controller),
      _searchType(searchType),
      _seed(seed + threadId),
      _timelimit(timeLimit),
      _shouldStop(shouldStop) {}

std::unique_ptr<search::MetaHeuristic> SolverThread::createMetaHeuristic(
    search::RandomProvider& randomProvider,
    const search::Assignment& assignment) const {
  return std::make_unique<search::Annealer>(
      randomProvider, _annealingScheduleFactory->create(), assignment);
}

[[gnu::always_inline]] inline std::vector<
    std::shared_ptr<invariantgraph::VarNode>>
SolverThread::getOutputVarNodeIds() {
  return _outputVarNodeIds;
}

void SolverThread::solve() {
  try {
    // Create the propagation solver
    propagation::Solver solver;
    solver.open();

    invariantgraph::SolverMapping mapping = _invariantGraph->construct(solver);

    solver.close();

    // retrieve the variables that are to be outputted
    std::vector<propagation::VarViewId> outputVarIds;
    outputVarIds.reserve(_outputVarNodeIds.size());
    for (const auto& oId : _outputVarNodeIds) {
      outputVarIds.emplace_back(mapping.solverId(oId));
    }

    search::Assignment assignment(
        solver, mapping.globalNeighborhood(), mapping.totalViolationId(),
        mapping.objectiveId(), mapping.objectiveDirection(),
        mapping.objectiveOptimalValue());

    // TODO: This can possibly be extracted, or restricted to one thread
    if (mapping.globalNeighborhood()->coveredVars().empty()) {
      _threadController->trySolution(
          static_cast<Int>(_threadId),
          search::SavedAssignment(assignment, outputVarIds), nullptr);
    } else {
      search::RandomProvider randomProvider(_seed);
      search::SearchProcedure search(
          randomProvider, assignment, mapping.globalNeighborhood(), _searchType,
          _threadController, outputVarIds, static_cast<Int>(_threadId));

      search::SearchController searchController(
          mapping.objectiveDirection() == ObjectiveDirection::NONE, _timelimit,
          _shouldStop, _threadController);

      search.run(searchController,
                 createMetaHeuristic(randomProvider, assignment));
    }
  } catch (const std::exception&) {
    _threadController->recordFatalError(
        std::current_exception(), static_cast<Int>(_threadId), "solver thread");
  } catch (...) {
    _threadController->recordFatalError(
        std::current_exception(), static_cast<Int>(_threadId), "solver thread");
  }
  _threadController->threadIsDone();
}

}  // namespace atlantis