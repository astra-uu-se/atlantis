#include "atlantis/invariantgraph/invariantNodes/intDivNode.hpp"

#include <limits>
#include <stack>

#include "../parseHelper.hpp"
#include "atlantis/invariantgraph/constraintSolver.hpp"
#include "atlantis/invariantgraph/fzn/fzn_all_different_int.hpp"
#include "atlantis/invariantgraph/invariantGraph.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/invariantgraph/views/intAbsNode.hpp"
#include "atlantis/invariantgraph/violationInvariantNodes/intRelNode.hpp"
#include "atlantis/propagation/invariants/intDiv.hpp"
#include "atlantis/propagation/solverBase.hpp"
#include "atlantis/utils/domains.hpp"
#include "atlantis/utils/overflow.hpp"

namespace atlantis::invariantgraph {

IntDivNode::IntDivNode(InvariantGraph& graph, VarNode& numerator,
                       VarNode& denominator, VarNode& quotient)
    : InvariantNode(graph, {quotient.ptr()}, {numerator.ptr(), denominator.ptr()}) {}

void IntDivNode::init() {
  InvariantNode::init();
  assert(quotient().isIntVar());
  assert(numerator().isIntVar());
  assert(denominator().isIntVar());
}
void IntDivNode::postConstraint() {
  InvariantNode::postConstraint();
  constraintSolver().int_div(numerator().constraintVarId(),
                             denominator().constraintVarId(),
                             quotient().constraintVarId());
}

void IntDivNode::updateState() {
  if (!denominator().isFixed()) {
    const bool belowZero = denominator().lowerBound() < 0;
    const bool aboveZero = 0 < denominator().upperBound();
    if (belowZero && aboveZero) {
      denominator().tightenDomainType(DomainType::DOM_DOMAIN);
    } else if (belowZero) {
      denominator().tightenDomainType(DomainType::DOM_UPPER_BOUND);
    } else if (aboveZero) {
      denominator().tightenDomainType(DomainType::DOM_LOWER_BOUND);
    }
  }
  size_t numFixed = 0;
  const std::array<std::shared_ptr<VarNode>, 3> varNodes{
      numerator().ptr(), denominator().ptr(), quotient().ptr()};
  for (const auto& vNode : varNodes) {
    numFixed += vNode->isFixed() ? 1 : 0;
  }
  if (numFixed >= 2) {
    setState(InvariantNodeState::SUBSUMED);
    if (numFixed == 3) {
      return;
    }
    for (const auto& vNode : varNodes) {
      if (!vNode->isFixed()) {
        vNode->tightenDomainType();
      }
    }
  }
}

bool IntDivNode::canBeReplaced() const {
  return state() == InvariantNodeState::ACTIVE &&
         ((denominator().isFixed() &&
           denominator().lowerBound() == 1) ||
          ((!numerator().isFixed() ||
            !denominator().isFixed()) &&
           quotient().isFixed() &&
           quotient().lowerBound() == 0));
}

bool IntDivNode::replace() {
  if (!canBeReplaced()) {
    return false;
  }
  const auto& dNode = denominator();
  if (dNode.isFixed() && dNode.lowerBound() == 1) {
    invariantGraph().replaceVarNode(quotient(), numerator());
    return true;
  }
  assert((!numerator().isFixed() || !dNode.isFixed()) &&
         quotient().isFixed() &&
         quotient().lowerBound() == 0);
  if (!numerator().isFixed() && !dNode.isFixed()) {
    if (numerator().lowerBound() >= 0 && dNode.lowerBound() >= 0) {
      invariantGraph().addInvariantNode(std::make_shared<IntRelNode>(
          invariantGraph(), numerator(), RelationType::REL_TYPE_LT,
          denominator()));
      return true;
    }
    if (numerator().upperBound() <= 0 && dNode.upperBound() <= 0) {
      invariantGraph().addInvariantNode(
          std::make_shared<IntRelNode>(invariantGraph(), denominator(),
                                       RelationType::REL_TYPE_LT, numerator()));
      return true;
    }
    if (numerator().lowerBound() >= 0) {
      assert(dNode.lowerBound() < 0);
      auto& dAbs =
          invariantGraph().retrieveIntVarNode(std::make_shared<SearchDomain>(
              1, std::max(dNode.upperBound(), -dNode.lowerBound())));
      invariantGraph().addInvariantNode(
          std::make_shared<IntAbsNode>(invariantGraph(), denominator(), dAbs));
      invariantGraph().addInvariantNode(std::make_shared<IntRelNode>(
          invariantGraph(), numerator(), RelationType::REL_TYPE_LT, dAbs));
      return true;
    }
    if (dNode.lowerBound() >= 0) {
      assert(numerator().lowerBound() < 0);
      auto& nAbs =
          invariantGraph().retrieveIntVarNode(std::make_shared<SearchDomain>(
              0, std::max(numerator().upperBound(), -numerator().lowerBound())));
      invariantGraph().addInvariantNode(
          std::make_shared<IntAbsNode>(invariantGraph(), numerator(), nAbs));
      invariantGraph().addInvariantNode(std::make_shared<IntRelNode>(
          invariantGraph(), nAbs, RelationType::REL_TYPE_LT, denominator()));
      return true;
    }
    assert(numerator().lowerBound() < 0);
    assert(dNode.lowerBound() < 0);
    auto& nAbs =
        invariantGraph().retrieveIntVarNode(std::make_shared<SearchDomain>(
            0, std::max(numerator().upperBound(), -numerator().lowerBound())));
    auto& dAbs =
        invariantGraph().retrieveIntVarNode(std::make_shared<SearchDomain>(
            1, std::max(dNode.upperBound(), -dNode.lowerBound())));
    invariantGraph().addInvariantNode(
        std::make_shared<IntAbsNode>(invariantGraph(), numerator(), nAbs));
    invariantGraph().addInvariantNode(
        std::make_shared<IntAbsNode>(invariantGraph(), denominator(), dAbs));
    invariantGraph().addInvariantNode(std::make_shared<IntRelNode>(
        invariantGraph(), nAbs, RelationType::REL_TYPE_LT, dAbs));
    return true;
  }
  if (!numerator().isFixed()) {
    assert(dNode.isFixed());
    assert(dNode.lowerBound() > 0 ? -dNode.lowerBound() < numerator().lowerBound()
                                  : dNode.lowerBound() < numerator().lowerBound());
    assert(dNode.lowerBound() < 0 ? -dNode.lowerBound() > numerator().upperBound()
                                  : dNode.lowerBound() > numerator().upperBound());
    return true;
  }
  assert(!dNode.isFixed());
  assert(numerator().isFixed());
  assert(std::min(-numerator().lowerBound(), numerator().lowerBound()) + 1 <
         dNode.lowerBound());
  assert(dNode.upperBound() <
         std::max(-numerator().lowerBound(), numerator().lowerBound()) - 1);
  return true;
}

void IntDivNode::registerOutputVars(propagation::SolverBase& solver,
                                    SolverMapping& mapping) const {
  makeSolverVar(quotient(), solver, mapping);
  assert(std::ranges::all_of(outputVarNodes().begin(), outputVarNodes().end(),
                             [&](const std::shared_ptr<VarNode>& vId) {
                               return mapping.solverId(vId) !=
                                      propagation::NULL_ID;
                             }));
}

void IntDivNode::registerNode(propagation::SolverBase& solver,
                              SolverMapping& mapping) const {
  assert(mapping.solverId(quotient()) != propagation::NULL_ID);
  assert(mapping.solverId(quotient()).isVar());
  assert(denominator().lowerBound() != 0 ||
         denominator().upperBound() != 0);
  const propagation::VarViewId denominatorSolverId =
      mapping.solverId(denominator());
  if (denominatorSolverId.isVar() &&
      solver.lowerBound(denominatorSolverId) == 0 &&
      solver.upperBound(denominatorSolverId) == 0) {
    solver.updateBounds(static_cast<propagation::VarId>(denominatorSolverId),
                        denominator().lowerBound(),
                        denominator().upperBound(), true);
  }

  solver.makeInvariant<propagation::IntDiv>(
      solver, mapping.solverId(quotient()), mapping.solverId(numerator()),
      mapping.solverId(denominator()));
}

const VarNode& IntDivNode::numerator() const noexcept {
  return *staticInputVarNodes().front();
}
const VarNode& IntDivNode::denominator() const noexcept {
  return *staticInputVarNodes().back();
}
const VarNode& IntDivNode::quotient() const noexcept {
  return *outputVarNodes().front();
}

VarNode& IntDivNode::numerator() noexcept {
  return *staticInputVarNodes().front();
}
VarNode& IntDivNode::denominator() noexcept {
  return *staticInputVarNodes().back();
}
VarNode& IntDivNode::quotient() noexcept {
  return *outputVarNodes().front();
}

std::string IntDivNode::dotLangIdentifier() const { return "int_div"; }

}  // namespace atlantis::invariantgraph
