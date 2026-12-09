#pragma once

#include <vector>

#include "atlantis/invariantgraph/types.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/propagation/types.hpp"
#include "atlantis/types.hpp"

namespace atlantis::propagation {
class SolverBase;  //  forward declaration;
}

namespace atlantis::invariantgraph {
class ConstraintSolver;

class InvariantGraph;  // forward declaration;

/**
 * A node in the invariant graph which defines a number of variables. This could
 * be an invariant, a violation invariant (which defines a violation), or a
 * view.
 */

class InvariantNode : public std::enable_shared_from_this<InvariantNode> {
  InvariantGraph& _invariantGraph;
  bool _isReified;
  bool _shouldHold;
  InvariantNodeState _state{InvariantNodeState::UNINITIALIZED};
  size_t _mappingId{NULL_NODE_ID};

  explicit InvariantNode(InvariantGraph& graph,
                         std::vector<std::shared_ptr<VarNode>>&& outputs,
                         std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                         std::vector<std::shared_ptr<VarNode>>&& dynamicInputs,
                         const std::shared_ptr<VarNode>& reifiedViolation,
                         bool shouldHold);

  void updateReified();

 protected:
  std::vector<std::shared_ptr<VarNode>> _outputVarNodes;
  std::vector<std::shared_ptr<VarNode>> _staticInputVarNodes;
  std::vector<std::shared_ptr<VarNode>> _dynamicInputVarNodes;

  VarNode& outputVarNode(size_t) const;
  VarNode& staticInputVarNode(size_t) const;
  VarNode& dynamicInputVarNode(size_t) const;

  explicit InvariantNode(
      InvariantGraph& graph, std::vector<std::shared_ptr<VarNode>>&& outputIds,
      std::vector<std::shared_ptr<VarNode>>&& staticInputIds = {},
      std::vector<std::shared_ptr<VarNode>>&& dynamicInputIds = {});

  explicit InvariantNode(InvariantGraph& graph,
                         std::vector<std::shared_ptr<VarNode>>&& outputs,
                         std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                         VarNode& reifiedViolation);

  explicit InvariantNode(InvariantGraph& graph,
                         std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                         VarNode& reifiedViolation);

  explicit InvariantNode(InvariantGraph& graph,
                         std::vector<std::shared_ptr<VarNode>>&& outputs,
                         std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                         bool shouldHold);

  explicit InvariantNode(InvariantGraph& graph,
                         std::vector<std::shared_ptr<VarNode>>&& staticInputs,
                         bool shouldHold);

  void fixReified(bool);

  [[nodiscard]] bool shouldHold() const noexcept;

  void setShouldHold(bool) noexcept;

  propagation::VarViewId registerViolation(Int initialValue,
                                           propagation::SolverBase&,
                                           SolverMapping&) const;

  propagation::VarViewId registerViolation(propagation::SolverBase&,
                                           SolverMapping&) const;

 public:
  InvariantNode(const InvariantNode&) = delete;
  InvariantNode(InvariantNode&&) = delete;

  std::shared_ptr<InvariantNode> ptr();

  [[nodiscard]] std::shared_ptr<const InvariantNode> ptr() const;

  virtual ~InvariantNode() = default;

  [[nodiscard]] InvariantGraph& invariantGraph();

  [[nodiscard]] ConstraintSolver& constraintSolver();

  [[nodiscard]] const InvariantGraph& invariantGraph() const;

  [[nodiscard]] const ConstraintSolver& constraintSolver() const;

  virtual void init();

  void setMappingId(size_t);

  size_t mappingId() const;

  virtual void postConstraint();

  [[nodiscard]] bool isReified() const noexcept;

  [[nodiscard]] bool isViolationInvariant() const;

  [[nodiscard]] std::shared_ptr<VarNode> reifiedViolationNode();

  virtual void updateState();

  [[nodiscard]] virtual bool constrainsOutput(
      const VarNode& outputVarNode) const;

  [[nodiscard]] virtual bool canBeReplaced() const;

  [[nodiscard]] virtual bool replace();

  [[nodiscard]] virtual std::pair<size_t, size_t> implicitRank() const;

  [[nodiscard]] virtual bool canBeMadeImplicit() const;

  [[nodiscard]] virtual bool makeImplicit();

  [[nodiscard]] InvariantNodeState state() const;

  /**
   * @return The violation variable of this variable defining node. Only
   * applicable if the current node is a violation invariant. If this node does
   * not define a violation variable, this method returns propagation::NULL_ID.
   */
  [[nodiscard]] propagation::VarViewId violationVarId(
      const SolverMapping&) const;

  propagation::VarViewId setViolationVarId(const propagation::VarViewId varId,
                                           SolverMapping& mapping) const;

  /**
   * @return The variable nodes defined by this node.
   */
  [[nodiscard]] const std::vector<std::shared_ptr<VarNode>>& outputVarNodes()
      const;

  [[nodiscard]] const std::vector<std::shared_ptr<VarNode>>&
  staticInputVarNodes() const;

  [[nodiscard]] const std::vector<std::shared_ptr<VarNode>>&
  dynamicInputVarNodes() const;

  void setState(InvariantNodeState);

  void deactivate();

  void replaceDefinedVar(VarNode& oldOutputVarNode, VarNode& newOutputVarNode);

  void removeStaticInputVarNode(VarNode&);

  void removeStaticInputAtIndex(size_t);

  void removeDynamicInputVarNode(VarNode&);

  void removeDynamicInputAtIndex(size_t);

  virtual void removeOutputVarNode(VarNode&);

  virtual void removeOutputAtIndex(size_t);

  void eraseStaticInputVarNode(size_t index);

  void eraseDynamicInputVarNode(size_t index);

  void replaceStaticInputVarNode(VarNode& oldStaticVar,
                                 const std::shared_ptr<VarNode>& newStaticVar);

  void replaceDynamicInputVarNode(
      VarNode& oldDynamicVar, const std::shared_ptr<VarNode>& newDynamicVar);

  [[nodiscard]] std::vector<
      std::pair<std::shared_ptr<VarNode>, std::shared_ptr<VarNode>>>
  splitOutputVarNodes();

  propagation::VarViewId makeSolverVar(const VarNode& varNode,
                                       propagation::SolverBase&,
                                       SolverMapping&) const;

  static propagation::VarViewId makeSolverVar(const VarNode& varNode,
                                              Int initialValue,
                                              propagation::SolverBase&,
                                              SolverMapping&);

  void markOutputTo(const std::shared_ptr<VarNode>& varNode, bool registerHere);

  void markStaticInputTo(const std::shared_ptr<VarNode>& varNode,
                         bool registerHere);

  void markDynamicInputTo(const std::shared_ptr<VarNode>& varNode,
                          bool registerHere);

  virtual void registerOutputVars(propagation::SolverBase&,
                                  SolverMapping&) const = 0;

  virtual void registerNode(propagation::SolverBase&, SolverMapping&) const = 0;

  [[nodiscard]] virtual std::string dotLangIdentifier() const = 0;

  virtual std::ostream& dotLangEdges(std::ostream&) const;

  virtual std::ostream& dotLangEntry(std::ostream&) const;
};

}  // namespace atlantis::invariantgraph
