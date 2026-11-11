#pragma once

#include "atlantis/invariantgraph/invariantNode.hpp"

namespace atlantis::invariantgraph {

/**
 * Serves as a marker for the invariant graph to start the application to the
 * propagation solver.
 */
class ViolationInvariantNode : public InvariantNode {
  bool _isReified;
  bool _shouldHold;

  explicit ViolationInvariantNode(InvariantGraph& graph,
                                  std::vector<std::shared_ptr<VarNode>>&& outputs,
                                  std::vector<std::shared_ptr<VarNode>>&& inputs,
                                  const std::shared_ptr<VarNode>& reifiedViolation,
                                  bool shouldHold);

 public:
  explicit ViolationInvariantNode(InvariantGraph& graph,
                                  std::vector<std::shared_ptr<VarNode>>&& outputs,
                                  std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                                  VarNode& reifiedViolation);

  explicit ViolationInvariantNode(InvariantGraph& graph,
                                  std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                                  VarNode& reifiedViolation);

  explicit ViolationInvariantNode(InvariantGraph& graph,
                                  std::vector<std::shared_ptr<VarNode>>&& outputs,
                                  std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                                  bool shouldHold);

  explicit ViolationInvariantNode(InvariantGraph& graph,
                                  std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                                  bool shouldHold);

  void updateState() override;

  [[nodiscard]] bool constrainsOutput(const VarNode&) const override;
};

}  // namespace atlantis::invariantgraph
