#include "atlantis/invariantgraph/violationInvariantNodes/boolOrNode.hpp"

#include "../parseHelper.hpp"
#include "atlantis/invariantgraph/constraintSolver.hpp"
#include "atlantis/invariantgraph/fzn/fzn_all_different_int.hpp"
#include "atlantis/invariantgraph/invariantGraph.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/propagation/invariants/boolOr.hpp"
#include "atlantis/propagation/solverBase.hpp"
#include "atlantis/propagation/views/notEqualConst.hpp"

namespace atlantis::invariantgraph {

BoolOrNode::BoolOrNode(InvariantGraph& graph, VarNode& a, VarNode& b,
                       VarNode& r)
    : InvariantNode(
          graph, std::vector<std::shared_ptr<VarNode>>{a.ptr(), b.ptr()}, r) {}

BoolOrNode::BoolOrNode(InvariantGraph& graph, VarNode& a, VarNode& b,
                       const bool shouldHold)
    : InvariantNode(graph,
                    std::vector<std::shared_ptr<VarNode>>{a.ptr(), b.ptr()},
                    shouldHold) {}

void BoolOrNode::init() {
  InvariantNode::init();
  assert(!isReified() || !reifiedViolationNode()->isIntVar());
  assert(std::ranges::none_of(staticInputVarNodes().begin(),
                              staticInputVarNodes().end(),
                              [&](const std::shared_ptr<VarNode>& vNode) {
                                return vNode->isIntVar();
                              }));
}

void BoolOrNode::postConstraint() {
  InvariantNode::postConstraint();
  if (isReified()) {
    constraintSolver().bool_or_reif(staticInputVarNode(0).constraintVarId(),
                                    staticInputVarNode(1).constraintVarId(),
                                    reifiedViolationNode()->constraintVarId());
  } else {
    constraintSolver().bool_or(staticInputVarNode(0).constraintVarId(),
                               staticInputVarNode(1).constraintVarId(),
                               shouldHold());
  }
}

void BoolOrNode::updateState() {
  InvariantNode::updateState();
  if (isReified()) {
    return;
  }
  if (shouldHold()) {
    const bool alwaysHolds = (a().isFixed() && a().inDomain(bool{true})) ||
                             (b().isFixed() && b().inDomain(bool{true}));
    if (alwaysHolds) {
      setState(InvariantNodeState::SUBSUMED);
    }
  } else {
    const bool alwaysHolds = a().isFixed() && a().inDomain(bool{false}) &&
                             b().isFixed() && b().inDomain(bool{false});
    if (alwaysHolds) {
      setState(InvariantNodeState::SUBSUMED);
    }
  }
}

bool BoolOrNode::canBeReplaced() const {
  return state() == InvariantNodeState::ACTIVE && isReified() &&
         a().isFixed() != b().isFixed();
}

bool BoolOrNode::replace() {
  if (!canBeReplaced()) {
    return false;
  }

  invariantGraph().replaceVarNode(*reifiedViolationNode(),
                                  a().isFixed() ? b() : a());
  return true;
}

void BoolOrNode::registerOutputVars(propagation::SolverBase& solver,
                                    SolverMapping& mapping) const {
  if (violationVarId(mapping) == propagation::NULL_ID) {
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
  assert(std::ranges::all_of(outputVarNodes().begin(), outputVarNodes().end(),
                             [&](const std::shared_ptr<VarNode>& vId) {
                               return mapping.solverId(vId) !=
                                      propagation::NULL_ID;
                             }));
}

void BoolOrNode::registerNode(propagation::SolverBase& solver,
                              SolverMapping& mapping) const {
  assert(violationVarId(mapping) != propagation::NULL_ID);
  assert(violationVarId(mapping).isVar());

  solver.makeInvariant<propagation::BoolOr>(solver, violationVarId(mapping),
                                            mapping.solverId(a()),
                                            mapping.solverId(b()));
}

std::string BoolOrNode::dotLangIdentifier() const { return "bool_or"; }

}  // namespace atlantis::invariantgraph
