#include "atlantis/invariantgraph/invariantNodes/arrayIntMaximumNode.hpp"

#include <algorithm>
#include <limits>
#include <utility>

#include "../parseHelper.hpp"
#include "atlantis/invariantgraph/constraintSolver.hpp"
#include "atlantis/invariantgraph/invariantGraph.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/invariantgraph/violationInvariantNodes/countRelNode.hpp"
#include "atlantis/propagation/invariants/max.hpp"
#include "atlantis/propagation/solverBase.hpp"
#include "atlantis/propagation/views/intMaxView.hpp"

namespace atlantis::invariantgraph {

ArrayIntMaximumNode::ArrayIntMaximumNode(InvariantGraph& graph, VarNode& a,
                                         VarNode& b, VarNode& output)
    : ArrayIntMaximumNode(
          graph, std::vector<std::shared_ptr<VarNode>>{a.ptr(), b.ptr()},
          output) {}

ArrayIntMaximumNode::ArrayIntMaximumNode(
    InvariantGraph& graph, std::vector<std::shared_ptr<VarNode>>&& vars,
    VarNode& output)
    : InvariantNode(graph, {output.ptr()}, std::move(vars)),
      _lowerBound(std::numeric_limits<Int>::min()) {}

void ArrayIntMaximumNode::init() {
  InvariantNode::init();
  assert(outputVarNode(0).isIntVar());
  assert(std::ranges::all_of(staticInputVarNodes().begin(),
                             staticInputVarNodes().end(),
                             [&](const std::shared_ptr<VarNode>& vNode) {
                               return vNode->isIntVar();
                             }));
}

void ArrayIntMaximumNode::postConstraint() {
  constraintSolver().array_int_maximum(
      toConstraintVarIds(staticInputVarNodes()),
      outputVarNode(0).constraintVarId());
}

void ArrayIntMaximumNode::updateState() {
  InvariantNode::updateState();
  const auto duplicateIndices = duplicateVarNodeIndices(staticInputVarNodes());
  for (Int i = static_cast<Int>(duplicateIndices->size() - 1); i >= 0; --i) {
    removeStaticInputAtIndex(i);
  }

  const Int outputLb = outputVarNode(0).lowerBound();
  const Int outputUb = outputVarNode(0).upperBound();

  for (Int i = static_cast<Int>(staticInputVarNodes().size()) - 1; i >= 0;
       --i) {
    const Int inputLb = staticInputVarNodes()[i]->lowerBound();
    const Int inputUb = staticInputVarNodes()[i]->upperBound();
    _lowerBound = std::max(_lowerBound, inputLb);
    if (inputLb == inputUb) {
      if (inputLb == outputUb) {
        setState(InvariantNodeState::SUBSUMED);
        return;
      }
      removeStaticInputAtIndex(i);
    }
  }
  for (Int i = static_cast<Int>(staticInputVarNodes().size()) - 1; i >= 0;
       --i) {
    if (staticInputVarNodes()[i]->upperBound() <= _lowerBound) {
      removeStaticInputAtIndex(i);
    }
  }
  assert(_lowerBound <= outputLb);
  if (staticInputVarNodes().empty()) {
    outputVarNode(0).tightenDomainType();
    setState(InvariantNodeState::SUBSUMED);
  }
}

bool ArrayIntMaximumNode::constrainsOutput(const VarNode&) const {
  Int lb = std::numeric_limits<Int>::min();
  Int ub = std::numeric_limits<Int>::min();
  for (const auto& vNode : staticInputVarNodes()) {
    lb = std::max(lb, vNode->lowerBound());
    ub = std::max(ub, vNode->upperBound());
  }
  if (lb < _lowerBound) {
    return true;
  }
  return !outputVarNode(0).constDomain()->contains(lb, ub);
}

bool ArrayIntMaximumNode::canBeReplaced() const {
  if (state() != InvariantNodeState::ACTIVE) {
    return false;
  }
  if (staticInputVarNodes().size() == 1 &&
      _lowerBound <= staticInputVarNode(0).lowerBound()) {
    return true;
  }
  if (outputVarNode(0).isFixed()) {
    return true;
  }
  return false;
}

bool ArrayIntMaximumNode::replace() {
  if (!canBeReplaced()) {
    return false;
  }
  if (staticInputVarNodes().size() == 1 &&
      _lowerBound <= staticInputVarNode(0).lowerBound()) {
    invariantGraph().replaceVarNode(outputVarNode(0), staticInputVarNode(0));
    return true;
  }
  assert(outputVarNodes().size() == 1 && outputVarNode(0).isFixed());
  invariantGraph().addInvariantNode(std::make_shared<CountRelNode>(
      invariantGraph(), Int{1}, RelationType::REL_TYPE_LE,
      std::vector<std::shared_ptr<VarNode>>{staticInputVarNodes()},
      outputVarNode(0).lowerBound(), true));
  return true;
}

void ArrayIntMaximumNode::registerOutputVars(propagation::SolverBase& solver,
                                             SolverMapping& mapping) const {
  if (staticInputVarNodes().size() == 1) {
    mapping.setSolverId(
        outputVarNode(0),
        solver.makeIntView<propagation::IntMaxView>(
            solver, mapping.solverId(staticInputVarNode(0)), _lowerBound));
  } else if (!staticInputVarNodes().empty()) {
    if (_lowerBound > staticInputVarNode(0).lowerBound()) {
      mapping.setIntermediateId(ptr(), solver.makeIntVar(0, 0, 0));
      mapping.setSolverId(
          outputVarNode(0),
          solver.makeIntView<propagation::IntMaxView>(
              solver, mapping.intermediateId(ptr()), _lowerBound));
    } else {
      makeSolverVar(outputVarNode(0), solver, mapping);
    }
  }
  assert(std::ranges::all_of(
      outputVarNodes(), [&](const std::shared_ptr<VarNode>& vId) {
        return mapping.solverId(vId) != propagation::NULL_ID;
      }));
}

void ArrayIntMaximumNode::registerNode(propagation::SolverBase& solver,
                                       SolverMapping& mapping) const {
  if (staticInputVarNodes().size() <= 1) {
    return;
  }
  std::vector<propagation::VarViewId> solverVars;
  solverVars.reserve(staticInputVarNodes().size());
  std::ranges::transform(
      staticInputVarNodes(), std::back_inserter(solverVars),
      [&](const auto& vNode) { return mapping.solverId(vNode); });

  assert(mapping.solverId(outputVarNode(0)) != propagation::NULL_ID);
  assert(mapping.intermediateId(ptr()) != propagation::NULL_ID
             ? mapping.solverId(outputVarNode(0)).isView()
             : mapping.solverId(outputVarNode(0)).isVar());
  solver.makeInvariant<propagation::Max>(
      solver,
      mapping.intermediateId(ptr()) != propagation::NULL_ID
          ? mapping.intermediateId(ptr())
          : mapping.solverId(outputVarNode(0)),
      std::move(solverVars));
}

std::string ArrayIntMaximumNode::dotLangIdentifier() const { return "max"; }

}  // namespace atlantis::invariantgraph
