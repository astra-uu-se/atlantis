#include "atlantis/invariantgraph/violationInvariantNodes/inIntervalNode.hpp"

#include "../parseHelper.hpp"
#include "atlantis/invariantgraph/constraintSolver.hpp"
#include "atlantis/invariantgraph/fzn/fzn_all_different_int.hpp"
#include "atlantis/invariantgraph/invariantGraph.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/propagation/solverBase.hpp"
#include "atlantis/propagation/views/inIntervalConst.hpp"
#include "atlantis/propagation/views/notEqualConst.hpp"
#include "atlantis/utils/domains.hpp"

namespace atlantis::invariantgraph {

InIntervalNode::InIntervalNode(InvariantGraph& graph, VarNode& input,
                               const Int lb, const Int ub, VarNode& r)
    : InvariantNode(graph, {input.ptr()}, r), _lb(lb), _ub(ub) {}

InIntervalNode::InIntervalNode(InvariantGraph& graph, VarNode& input,
                               const Int lb, const Int ub,
                               const bool shouldHold)
    : InvariantNode(graph, {input.ptr()}, shouldHold), _lb(lb), _ub(ub) {}

void InIntervalNode::init() {
  InvariantNode::init();
  assert(!isReified() || reifiedViolationNode() != nullptr);
  assert(std::ranges::all_of(staticInputVarNodes().begin(),
                             staticInputVarNodes().end(),
                             [&](const std::shared_ptr<VarNode>& vNode) {
                               return vNode->isIntVar();
                             }));
}

void InIntervalNode::postConstraint() {
  InvariantNode::postConstraint();
  if (isReified()) {
    return invariantGraph().constraintSolver().set_in_reif(
        staticInputVarNode(0).constraintVarId(), _lb, _ub,
        reifiedViolationNode()->constraintVarId());
  }
  invariantGraph().constraintSolver().set_in(
      staticInputVarNode(0).constraintVarId(), _lb, _ub, shouldHold());
}

void InIntervalNode::updateState() {
  InvariantNode::updateState();
  if (!isReified()) {
    staticInputVarNode(0).tightenDomainType();
    setState(InvariantNodeState::SUBSUMED);
  }
}

void InIntervalNode::registerOutputVars(propagation::SolverBase& solver,
                                        SolverMapping& mapping) const {
  if (violationVarId(mapping) == propagation::NULL_ID) {
    if (shouldHold()) {
      setViolationVarId(
          solver.makeIntView<propagation::InIntervalConst>(
              solver, mapping.solverId(staticInputVarNodes().front()), _lb,
              _ub),
          mapping);
    } else {
      assert(!isReified());
      mapping.setIntermediateId(
          ptr(), solver.makeIntView<propagation::InIntervalConst>(
                     solver, mapping.solverId(staticInputVarNodes().front()),
                     _lb, _ub));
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

void InIntervalNode::registerNode(propagation::SolverBase&,
                                  SolverMapping&) const {}

std::string InIntervalNode::dotLangIdentifier() const { return "in_interval"; }

}  // namespace atlantis::invariantgraph
