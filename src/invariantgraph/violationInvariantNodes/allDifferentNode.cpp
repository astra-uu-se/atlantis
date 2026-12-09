#include "atlantis/invariantgraph/violationInvariantNodes/allDifferentNode.hpp"

#include <limits>
#include <utility>

#include "../implicitRanks.hpp"
#include "../parseHelper.hpp"
#include "atlantis/invariantgraph/constraintSolver.hpp"
#include "atlantis/invariantgraph/fzn/fzn_all_different_int.hpp"
#include "atlantis/invariantgraph/implicitConstraintNodes/allDifferentImplicitNode.hpp"
#include "atlantis/invariantgraph/invariantGraph.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/invariantgraph/violationInvariantNodes/boolAllEqualNode.hpp"
#include "atlantis/invariantgraph/violationInvariantNodes/intAllEqualNode.hpp"
#include "atlantis/propagation/solverBase.hpp"
#include "atlantis/propagation/views/notEqualConst.hpp"
#include "atlantis/propagation/violationInvariants/allDifferent.hpp"
#include "atlantis/propagation/violationInvariants/notEqual.hpp"
#include "atlantis/utils/domains.hpp"
#include "atlantis/utils/overflow.hpp"

namespace atlantis::invariantgraph {

AllDifferentNode::AllDifferentNode(InvariantGraph& graph, VarNode& a,
                                   VarNode& b, VarNode& r)
    : AllDifferentNode(
          graph, std::vector<std::shared_ptr<VarNode>>{a.ptr(), b.ptr()}, r) {}

AllDifferentNode::AllDifferentNode(InvariantGraph& graph, VarNode& a,
                                   VarNode& b, const bool shouldHold)
    : AllDifferentNode(graph,
                       std::vector<std::shared_ptr<VarNode>>{a.ptr(), b.ptr()},
                       shouldHold) {}

AllDifferentNode::AllDifferentNode(InvariantGraph& graph,
                                   std::vector<std::shared_ptr<VarNode>>&& vars,
                                   VarNode& r)
    : InvariantNode(graph, std::move(vars), r) {}

AllDifferentNode::AllDifferentNode(InvariantGraph& graph,
                                   std::vector<std::shared_ptr<VarNode>>&& vars,
                                   const bool shouldHold)
    : InvariantNode(graph, std::move(vars), shouldHold) {}

void AllDifferentNode::init() {
  InvariantNode::init();
  assert(!isReified() || reifiedViolationNode() != nullptr);
  assert(std::ranges::all_of(staticInputVarNodes().begin(),
                             staticInputVarNodes().end(),
                             [&](const std::shared_ptr<VarNode>& vNode) {
                               return vNode->isIntVar();
                             }));
}

void AllDifferentNode::postConstraint() {
  InvariantNode::postConstraint();
  if (staticInputVarNodes().size() == 2) {
    if (isReified()) {
      return constraintSolver().int_ne_reif(
          staticInputVarNode(0).constraintVarId(),
          staticInputVarNode(1).constraintVarId(),
          reifiedViolationNode()->constraintVarId());
    }
    return constraintSolver().int_ne(staticInputVarNode(0).constraintVarId(),
                                     staticInputVarNode(1).constraintVarId(),
                                     shouldHold());
  }
  if (isReified()) {
    return constraintSolver().fzn_all_different_int_reif(
        toConstraintVarIds(staticInputVarNodes()),
        reifiedViolationNode()->constraintVarId());
  }
  return constraintSolver().fzn_all_different_int(
      toConstraintVarIds(staticInputVarNodes()), shouldHold());
}

void AllDifferentNode::updateState() {
  InvariantNode::updateState();
  if (isReified()) {
    return;
  }
  std::vector<std::shared_ptr<VarNode>> varsToRemove;
  varsToRemove.reserve(staticInputVarNodes().size());
  if (!shouldHold()) {
    for (const auto& vNode : staticInputVarNodes()) {
      if (!vNode->isFixed()) {
        continue;
      }
      for (const Int val : _seenValues) {
        if (val == vNode->lowerBound()) {
          setState(InvariantNodeState::SUBSUMED);
          return;
        }
      }
      _seenValues.emplace_back(vNode->lowerBound());
      varsToRemove.emplace_back(vNode);
    }
  } else {
    for (const auto& vNode : staticInputVarNodes()) {
      if (vNode->isFixed()) {
        varsToRemove.emplace_back(vNode);
      }
    }
  }

  for (const auto& vNode : varsToRemove) {
    removeStaticInputVarNode(*vNode);
  }

  if (staticInputVarNodes().size() <= 1) {
    setState(InvariantNodeState::SUBSUMED);
  }
}

std::pair<size_t, size_t> AllDifferentNode::implicitRank() const {
  return {rank::IMPLICIT_RANK_ALL_DIFFERENT,
          staticInputVarNodes().size() + outputVarNodes().size()};
}

bool AllDifferentNode::canBeMadeImplicit() const {
  return state() == InvariantNodeState::ACTIVE && !isReified() &&
         shouldHold() &&
         std::ranges::all_of(staticInputVarNodes(), [&](const auto& vNode) {
           return vNode->definingNodes().empty();
         });
}

bool AllDifferentNode::makeImplicit() {
  if (!canBeMadeImplicit()) {
    return false;
  }
  invariantGraph().addImplicitConstraintNode(
      std::make_shared<AllDifferentImplicitNode>(
          invariantGraph(),
          std::vector<std::shared_ptr<VarNode>>{staticInputVarNodes()}));
  return true;
}

bool AllDifferentNode::canBeReplaced() const {
  return state() == InvariantNodeState::ACTIVE && !isReified() &&
         !shouldHold() && staticInputVarNodes().size() <= 2;
}

bool AllDifferentNode::replace() {
  if (!canBeReplaced()) {
    return false;
  }
  assert(staticInputVarNode(0).isIntVar());
  invariantGraph().addInvariantNode(std::make_shared<IntAllEqualNode>(
      invariantGraph(),
      std::vector<std::shared_ptr<VarNode>>{staticInputVarNodes()}));
  return true;
}

void AllDifferentNode::registerOutputVars(propagation::SolverBase& solver,
                                          SolverMapping& mapping) const {
  assert(state() == InvariantNodeState::ACTIVE);
  assert(!staticInputVarNodes().empty());
  if (!staticInputVarNodes().empty() &&
      violationVarId(mapping) == propagation::NULL_ID) {
    if (shouldHold()) {
      registerViolation(solver, mapping);
    } else {
      assert(!isReified());
      mapping.setIntermediateId(ptr(), solver.makeIntVar(0, 0, 0));
      setViolationVarId(solver.makeIntView<propagation::NotEqualConst>(
                            solver, mapping.intermediateId(ptr()), 0),
                        mapping);
    }
  }
  assert(outputVarNodes().size() <= 1);
  assert(outputVarNodes().empty() ||
         std::ranges::all_of(
             outputVarNodes(), [&](const std::shared_ptr<VarNode>& vId) {
               return mapping.solverId(vId) != propagation::NULL_ID;
             }));
}

void AllDifferentNode::registerNode(propagation::SolverBase& solver,
                                    SolverMapping& mapping) const {
  if (staticInputVarNodes().empty()) {
    return;
  }
  assert(violationVarId(mapping) != propagation::NULL_ID);
  assert(shouldHold() || mapping.intermediateId(ptr()) != propagation::NULL_ID);
  assert(shouldHold() ? violationVarId(mapping).isVar()
                      : mapping.intermediateId(ptr()).isVar());

  std::vector<propagation::VarViewId> solverVars;
  solverVars.reserve(staticInputVarNodes().size());
  std::ranges::transform(staticInputVarNodes().begin(),
                         staticInputVarNodes().end(),
                         std::back_inserter(solverVars),
                         [&](const auto& id) { return mapping.solverId(id); });

  if (solverVars.size() == 2) {
    solver.makeViolationInvariant<propagation::NotEqual>(
        solver,
        mapping.intermediateId(ptr()) != propagation::NULL_ID
            ? mapping.intermediateId(ptr())
            : violationVarId(mapping),
        solverVars.front(), solverVars.back());
  } else {
    solver.makeViolationInvariant<propagation::AllDifferent>(
        solver,
        mapping.intermediateId(ptr()) != propagation::NULL_ID
            ? mapping.intermediateId(ptr())
            : violationVarId(mapping),
        std::move(solverVars));
  }
}

std::string AllDifferentNode::dotLangIdentifier() const {
  return "all_different";
}

}  // namespace atlantis::invariantgraph
