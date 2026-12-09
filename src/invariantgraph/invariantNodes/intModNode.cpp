#include "atlantis/invariantgraph/invariantNodes/intModNode.hpp"

#include "../parseHelper.hpp"
#include "atlantis/invariantgraph/constraintSolver.hpp"
#include "atlantis/invariantgraph/fzn/fzn_all_different_int.hpp"
#include "atlantis/invariantgraph/invariantGraph.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/invariantgraph/views/intModViewNode.hpp"
#include "atlantis/propagation/invariants/mod.hpp"
#include "atlantis/propagation/solverBase.hpp"

namespace atlantis::invariantgraph {

IntModNode::IntModNode(InvariantGraph& graph, VarNode& numerator,
                       VarNode& denominator, VarNode& remainder)
    : InvariantNode(graph, {remainder.ptr()},
                    {numerator.ptr(), denominator.ptr()}) {}

void IntModNode::init() {
  InvariantNode::init();
  assert(remainder().isIntVar());
  assert(numerator().isIntVar());
  assert(denominator().isIntVar());
}

void IntModNode::postConstraint() {
  InvariantNode::postConstraint();
  constraintSolver().int_mod(numerator().constraintVarId(),
                             denominator().constraintVarId(),
                             remainder().constraintVarId());
}

void IntModNode::updateState() {
  if (remainder().isFixed()) {
    const bool overZero =
        numerator().lowerBound() < 0 && 0 < numerator().upperBound() &&
        denominator().lowerBound() < 0 && 0 < denominator().upperBound();
    if (!numerator().isFixed()) {
      numerator().tightenDomainType(overZero ? DomainType::DOM_DOMAIN
                                             : DomainType::DOM_RANGE);
    }
    if (!denominator().isFixed()) {
      denominator().tightenDomainType(overZero ? DomainType::DOM_DOMAIN
                                               : DomainType::DOM_RANGE);
    }
    setState(InvariantNodeState::SUBSUMED);
  }
}

bool IntModNode::canBeReplaced() const {
  return state() == InvariantNodeState::ACTIVE && denominator().isFixed();
}

bool IntModNode::replace() {
  if (!canBeReplaced()) {
    return false;
  }
  assert(denominator().isFixed());
  invariantGraph().addInvariantNode(std::make_shared<IntModViewNode>(
      invariantGraph(), numerator(), remainder(), denominator().lowerBound()));
  return true;
}

void IntModNode::registerOutputVars(propagation::SolverBase& solver,
                                    SolverMapping& mapping) const {
  makeSolverVar(remainder(), solver, mapping);
  assert(std::ranges::all_of(outputVarNodes().begin(), outputVarNodes().end(),
                             [&](const std::shared_ptr<VarNode>& vId) {
                               return mapping.solverId(vId) !=
                                      propagation::NULL_ID;
                             }));
}

void IntModNode::registerNode(propagation::SolverBase& solver,
                              SolverMapping& mapping) const {
  assert(mapping.solverId(outputVarNodes().front()) != propagation::NULL_ID);
  assert(mapping.solverId(outputVarNodes().front()).isVar());

  solver.makeInvariant<propagation::Mod>(
      solver, mapping.solverId(outputVarNodes().front()),
      mapping.solverId(numerator()), mapping.solverId(denominator()));
}

VarNode& IntModNode::numerator() const {
  return *staticInputVarNodes().front();
}
VarNode& IntModNode::denominator() const {
  return *staticInputVarNodes().back();
}
VarNode& IntModNode::remainder() const { return *outputVarNodes().front(); }

std::string IntModNode::dotLangIdentifier() const { return "int_mod"; }

}  // namespace atlantis::invariantgraph
