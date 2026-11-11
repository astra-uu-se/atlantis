#include "atlantis/invariantgraph/violationInvariantNode.hpp"

#include <cassert>

#include "atlantis/invariantgraph/fzn/array_bool_and.hpp"
#include "atlantis/invariantgraph/invariantGraph.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/propagation/solverBase.hpp"

namespace atlantis::invariantgraph {

static std::vector<std::shared_ptr<VarNode>> combine(const std::shared_ptr<VarNode>& reified,
                                      std::vector<std::shared_ptr<VarNode>>&& outputs) {
  if (reified == nullptr) {
    return std::move(outputs);
  }
  outputs.insert(outputs.begin(), reified);
  return std::move(outputs);
}

/**
 * Serves as a marker for the invariant invariantGraph() to start the
 * application to the propagation solver.
 */

ViolationInvariantNode::ViolationInvariantNode(
    InvariantGraph& graph, std::vector<std::shared_ptr<VarNode>>&& outputs,
    std::vector<std::shared_ptr<VarNode>>&& staticInputs, const std::shared_ptr<VarNode>& reifiedViolation,
    bool shouldHold)
    : InvariantNode(graph, combine(reifiedViolation, std::move(outputs)),
                    std::move(staticInputs)),
      _isReified(reifiedViolation != nullptr),
      _shouldHold(shouldHold) {
  assert((!ViolationInvariantNode::isReified() &&
          reifiedViolation == nullptr) ||
         (reifiedViolation != nullptr &&
          InvariantNode::outputVarNodes().front() == reifiedViolation));
}

ViolationInvariantNode::ViolationInvariantNode(
    InvariantGraph& graph, std::vector<std::shared_ptr<VarNode>>&& outputs,
    std::vector<std::shared_ptr<VarNode>>&& staticInputs, VarNode& reifiedViolation)
    : ViolationInvariantNode(graph, std::move(outputs),
                             std::move(staticInputs), reifiedViolation.ptr(),
                             true) {}

ViolationInvariantNode::ViolationInvariantNode(
    InvariantGraph& graph, std::vector<std::shared_ptr<VarNode>>&& staticInputs,
    VarNode& reifiedViolation)
    : ViolationInvariantNode(graph, {}, std::move(staticInputs),
                             reifiedViolation.ptr(), true) {}

ViolationInvariantNode::ViolationInvariantNode(
    InvariantGraph& graph, std::vector<std::shared_ptr<VarNode>>&& outputs,
    std::vector<std::shared_ptr<VarNode>>&& staticInputs,
    const bool shouldHold)
    : ViolationInvariantNode(graph, std::move(outputs),
                             std::move(staticInputs), nullptr,
                             shouldHold) {}

ViolationInvariantNode::ViolationInvariantNode(
    InvariantGraph& graph, std::vector<std::shared_ptr<VarNode>>&& staticInputs,
    bool shouldHold)
    : ViolationInvariantNode(graph, {}, std::move(staticInputs),
                             nullptr, shouldHold) {}

}  // namespace atlantis::invariantgraph
