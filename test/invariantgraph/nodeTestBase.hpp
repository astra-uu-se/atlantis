#pragma once

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <rapidcheck/gtest.h>

#include <utility>
#include <vector>

#include "atlantis/invariantgraph/implicitConstraintNode.hpp"
#include "atlantis/invariantgraph/invariantGraph.hpp"
#include "atlantis/invariantgraph/invariantNode.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/propagation/solver.hpp"
#include "atlantis/utils/domains.hpp"

namespace atlantis::testing {
using namespace atlantis::invariantgraph;

enum class InvariantNodeAction : unsigned char {
  NONE = 0,
  SUBSUME = 1,
  REPLACE = 2,
  MAKE_IMPLICIT = 3
};

enum class ViolationInvariantType : unsigned char {
  CONSTANT_TRUE = 0,
  CONSTANT_FALSE = 1,
  REIFIED = 2
};

struct Var {
  explicit Var(std::string i, std::vector<Int>&& d, const bool iv);
  explicit Var(std::string i, Int lb, Int ub, const bool iv)
      : identifier(std::move(i)), domain(std::pair{lb, ub}), isIntVar(iv) {
    EXPECT_LE(lb, ub);
  }
  static Var IntVar(const std::string& identifier, std::vector<Int>&& d);
  static Var BoolVar(const std::string& identifier);
  static Var BoolVar(const std::string& identifier, const bool val);

  std::string identifier;
  std::variant<std::vector<Int>, std::pair<Int, Int>> domain;
  bool isIntVar;
  void fixToValue(const Int value) { domain = std::vector<Int>{value}; }

  [[nodiscard]] size_t size() const;

  [[nodiscard]] bool empty() const { return size() == 0; }

  [[nodiscard]] Int val() const;

  void fixToValue(bool value);
};

struct ParamData {
  InvariantNodeAction action;
  ViolationInvariantType violType;
  int data;
  explicit ParamData(InvariantNodeAction a, ViolationInvariantType vt, int d);
  explicit ParamData(InvariantNodeAction a, ViolationInvariantType vt);
  explicit ParamData(InvariantNodeAction a, int d);
  explicit ParamData(InvariantNodeAction a);
  explicit ParamData(ViolationInvariantType vt, int d);
  explicit ParamData(ViolationInvariantType vt);
  explicit ParamData(int d);
  explicit ParamData();
};

template <class InvNode>
class NodeTestBase : public ::testing::TestWithParam<ParamData> {
 protected:
  ParamData _paramData{0};
  std::shared_ptr<propagation::Solver> _solver{nullptr};
  std::shared_ptr<SolverMapping> _solverMapping{nullptr};
  std::shared_ptr<InvariantGraph> _invariantGraph{nullptr};
  std::shared_ptr<InvariantNode> _invNode{nullptr};

  [[nodiscard]] bool shouldBeSubsumed() const {
    return _paramData.action == InvariantNodeAction::SUBSUME;
  }
  [[nodiscard]] bool shouldBeReplaced() const {
    return _paramData.action == InvariantNodeAction::REPLACE;
  }
  [[nodiscard]] bool shouldBeMadeImplicit() const {
    return _paramData.action == InvariantNodeAction::MAKE_IMPLICIT;
  }
  [[nodiscard]] bool shouldHold() const {
    return _paramData.violType == ViolationInvariantType::CONSTANT_TRUE;
  }
  [[nodiscard]] bool shouldFail() const {
    return _paramData.violType == ViolationInvariantType::CONSTANT_FALSE;
  }
  [[nodiscard]] bool isReified() const {
    return _paramData.violType == ViolationInvariantType::REIFIED;
  }

  void SetUp() override {
    _solver = std::make_unique<propagation::Solver>();
    _invariantGraph = std::make_unique<InvariantGraph>();
    _invariantGraph->open();
    _solverMapping = std::make_unique<SolverMapping>();
    _paramData = GetParam();
  }

  template <typename... Args>
  void createInvariantNode(Args&&... args) {
    EXPECT_EQ(_invNode, nullptr);
    _invNode = _invariantGraph->addInvariantNode(
        std::make_shared<InvNode>(std::forward<Args>(args)...));
  }

  template <typename... Args>
  void createImplicitConstraintNode(Args&&... args) {
    _invNode = _invariantGraph->addImplicitConstraintNode(
        std::make_shared<InvNode>(std::forward<Args>(args)...));
  }

  InvNode& invNode() {
    EXPECT_NE(_invNode, nullptr);
    return *std::dynamic_pointer_cast<InvNode>(_invNode);
  }

  [[nodiscard]] std::vector<std::shared_ptr<VarNode>> varNodes(
      const std::vector<std::string>& vars) {
    std::vector<std::shared_ptr<VarNode>> nodes;
    nodes.reserve(vars.size());
    for (const auto& var : vars) {
      nodes.emplace_back(varNode(var).ptr());
    }
    return nodes;
  }

  [[nodiscard]] std::vector<std::vector<std::shared_ptr<VarNode>>> varNodes(
      const std::vector<std::vector<std::string>>& vars) {
    std::vector<std::vector<std::shared_ptr<VarNode>>> ids(vars.size());
    for (size_t i = 0; i < vars.size(); ++i) {
      ids.at(i).resize(vars.at(i).size(), nullptr);
      for (size_t j = 0; j < vars.at(i).size(); ++j) {
        ids.at(i).at(j) = varNode(vars.at(i).at(j));
      }
    }
    return ids;
  }

  [[nodiscard]] std::vector<std::shared_ptr<VarNode>> varNodes(
      const std::vector<Var>& vars) {
    std::vector<std::shared_ptr<VarNode>> nodes;
    nodes.reserve(vars.size());
    for (const auto& var : vars) {
      nodes.emplace_back(varNode(var).ptr());
    }
    return nodes;
  }

  [[nodiscard]] std::vector<std::vector<std::shared_ptr<VarNode>>> varNodes(
      const std::vector<std::vector<Var>>& vars) {
    std::vector<std::vector<std::shared_ptr<VarNode>>> nodeMatrix(vars.size());
    for (size_t i = 0; i < vars.size(); ++i) {
      nodeMatrix.at(i).reserve(vars.at(i).size());
      for (const auto& var : vars.at(i)) {
        nodeMatrix.at(i).emplace_back(varNode(var).ptr());
      }
    }
    return nodeMatrix;
  }

  VarNode& retrieveIntVarNode(Int lb, Int ub, const std::string& identifier) {
    return _invariantGraph->retrieveIntVarNode(
        std::make_shared<SearchDomain>(lb, ub), identifier);
  }

  VarNode& retrieveIntVarNode(std::vector<Int>&& vals,
                              const std::string& identifier) {
    assert(!vals.empty());
    return _invariantGraph->retrieveIntVarNode(
        std::make_shared<SearchDomain>(std::move(vals)), identifier);
  }

  VarNode& retrieveIntVarNode(const Int val) {
    return _invariantGraph->retrieveIntVarNode(val);
  }

  VarNode& retrieveIntVarNode(const Var& var) {
    if (std::holds_alternative<std::vector<Int>>(var.domain)) {
      return retrieveIntVarNode(
          std::vector<Int>{std::get<std::vector<Int>>(var.domain)},
          var.identifier);
    }
    return retrieveIntVarNode(std::get<std::pair<Int, Int>>(var.domain).first,
                              std::get<std::pair<Int, Int>>(var.domain).second,
                              var.identifier);
  }

  VarNode& retrieveBoolVarNode(const std::string& identifier) {
    return _invariantGraph->retrieveBoolVarNode(identifier);
  }

  VarNode& retrieveBoolVarNode(const bool val, const std::string& identifier) {
    return _invariantGraph->retrieveBoolVarNode(val, identifier);
  }

  VarNode& retrieveBoolVarNode(const Var& var) {
    EXPECT_FALSE(var.empty());
    EXPECT_LE(var.size(), 2);
    if (var.size() == 1) {
      return retrieveBoolVarNode(var.val(), var.identifier);
    }
    return retrieveBoolVarNode(var.identifier);
  }

  [[nodiscard]] VarNode& varNode(const std::string& identifier) {
    return _invariantGraph->varNode(identifier);
  }

  [[nodiscard]] const VarNode& varNode(const std::string& identifier) const {
    return _invariantGraph->varNodeConst(identifier);
  }

  [[nodiscard]] VarNode& varNode(const Var& var) {
    return _invariantGraph->varNode(var.identifier);
  }

  [[nodiscard]] const VarNode& varNode(const Var& var) const {
    return _invariantGraph->varNodeConst(var.identifier);
  }

  [[nodiscard]] propagation::VarViewId varId(
      const std::string& identifier) const {
    return _solverMapping == nullptr
               ? propagation::VAR_VIEW_NULL_ID
               : _solverMapping->solverId(varNode(identifier));
  }

  [[nodiscard]] propagation::VarViewId varId(const Var& var) const {
    return varId(var.identifier);
  }

  [[nodiscard]] propagation::VarViewId varId(const VarNode& varNode) const {
    return _solverMapping == nullptr ? propagation::VAR_VIEW_NULL_ID
                                     : _solverMapping->solverId(varNode);
  }

  [[nodiscard]] propagation::VarViewId varId(
      const std::shared_ptr<const VarNode>& varNode) const {
    return _solverMapping == nullptr ? propagation::VAR_VIEW_NULL_ID
                                     : _solverMapping->solverId(varNode);
  }

  [[nodiscard]] std::vector<propagation::VarViewId> varIds(
      const std::vector<std::string>& identifiers) const {
    std::vector<propagation::VarViewId> ids;
    ids.reserve(identifiers.size());
    for (const auto& identifier : identifiers) {
      ids.emplace_back(varId(identifier));
    }
    return ids;
  }

  [[nodiscard]] std::vector<propagation::VarViewId> varIds(
      const std::vector<std::shared_ptr<VarNode>>& varNodeIds) const {
    std::vector<propagation::VarViewId> ids;
    ids.reserve(varNodeIds.size());
    for (const auto& id : varNodeIds) {
      ids.emplace_back(varId(id));
    }
    return ids;
  }

  void addInputVarsToSolver() {
    EXPECT_EQ(_solver->numVars(), 0);
    std::unordered_set<std::shared_ptr<VarNode>> visited;
    visited.reserve(invNode().staticInputVarNodes().size() +
                    invNode().dynamicInputVarNodes().size());
    const bool solverWasClosed = !_solver->isOpen();
    if (solverWasClosed) {
      _solver->open();
    }
    for (const std::shared_ptr<VarNode>& varNode :
         invNode().staticInputVarNodes()) {
      if (visited.contains(varNode)) {
        EXPECT_NE(varId(varNode), propagation::NULL_ID);
      } else {
        if (!varNode->isFixed()) {
          EXPECT_EQ(varId(varNode), propagation::NULL_ID);
        }
        visited.emplace(varNode);
      }
      if (varId(varNode) == propagation::NULL_ID) {
        const auto& [lb, ub] = varNode->bounds();
        EXPECT_NE(_solverMapping, nullptr);
        _solverMapping->setSolverId(varNode, _solver->makeIntVar(lb, lb, ub));
      }
      EXPECT_NE(varId(varNode), propagation::NULL_ID);
    }
    for (const std::shared_ptr<VarNode>& varNode :
         invNode().dynamicInputVarNodes()) {
      if (visited.contains(varNode)) {
        EXPECT_NE(varId(varNode), propagation::NULL_ID);
      } else {
        if (!varNode->isFixed()) {
          EXPECT_EQ(varId(varNode), propagation::NULL_ID);
        }
        visited.emplace(varNode);
      }
      if (varId(varNode) == propagation::NULL_ID) {
        const auto& [lb, ub] = varNode->bounds();
        EXPECT_NE(_solverMapping, nullptr);
        _solverMapping->setSolverId(varNode, _solver->makeIntVar(lb, lb, ub));
      }
      EXPECT_NE(varId(varNode), propagation::NULL_ID);
    }
    expectInputsRegistered(invNode());
    if (solverWasClosed) {
      _solver->close();
    }
  }

  [[nodiscard]] propagation::VarViewId solverVarId(const VarNode& vNode) const {
    return _solverMapping == nullptr ? propagation::VAR_VIEW_NULL_ID
                                     : _solverMapping->solverId(vNode);
  }

  [[nodiscard]] propagation::VarViewId solverVarId(
      const std::shared_ptr<const VarNode>& vNode) const {
    EXPECT_NE(vNode, nullptr);
    return solverVarId(*vNode);
  }

  void expectInputsRegistered(
      const std::shared_ptr<const InvariantNode>& invNode) {
    return expectInputsRegistered(*invNode);
  }

  void expectInputsRegistered(const InvariantNode& invNode) {
    std::vector<bool> registered(_solver->numVars(), false);
    for (const auto& vNode : invNode.staticInputVarNodes()) {
      EXPECT_TRUE(solverVarId(vNode).isVar());
      EXPECT_NE(solverVarId(vNode), propagation::NULL_ID);
      if (!vNode->isFixed()) {
        EXPECT_FALSE(registered.at(size_t{solverVarId(vNode)}));
      }
      registered.at(size_t{solverVarId(vNode)}) = true;
    }
    for (const auto& vNode : invNode.dynamicInputVarNodes()) {
      EXPECT_TRUE(solverVarId(vNode).isVar());
      EXPECT_NE(solverVarId(vNode), propagation::NULL_ID);
      if (!vNode->isFixed()) {
        EXPECT_FALSE(registered.at(size_t{solverVarId(vNode)}));
      }
      registered.at(size_t{solverVarId(vNode)}) = true;
    }
    for (const bool r : registered) {
      EXPECT_TRUE(r);
    }
  }

  static void expectInputTo(
      const std::shared_ptr<const InvariantNode>& invNode) {
    return expectInputTo(*invNode);
  }

  static void expectInputTo(const InvariantNode& invNode) {
    for (const auto& vNode : invNode.staticInputVarNodes()) {
      bool found = false;
      for (const auto& otherInvNode : vNode->staticInputTo()) {
        if (otherInvNode.get() == &invNode) {
          found = true;
          break;
        }
      }
      EXPECT_TRUE(found);
    }
    for (const auto& vNode : invNode.dynamicInputVarNodes()) {
      bool found = false;
      for (const auto& otherInvNode : vNode->dynamicInputTo()) {
        if (otherInvNode.get() == &invNode) {
          found = true;
          break;
        }
      }
      EXPECT_TRUE(found);
    }
  }

  static void expectOutputOf(
      const std::shared_ptr<const InvariantNode>& invNode) {
    return expectOutputOf(*invNode);
  }

  static void expectOutputOf(const InvariantNode& invNode) {
    for (const auto& vNode : invNode.outputVarNodes()) {
      EXPECT_EQ(vNode->outputOf().get(), &invNode);
    }
  }

  [[nodiscard]] std::vector<Int> makeInputVals(
      const std::vector<Var>& inputVars) const {
    std::vector<Int> inputVals;
    inputVals.reserve(inputVars.size());
    for (const Var& var : inputVars) {
      inputVals.emplace_back(varNode(var).lowerBound());
    }
    if (!inputVals.empty()) {
      --inputVals.back();
    }
    return inputVals;
  }

  [[nodiscard]] std::vector<Int> makeInputVals(
      const std::vector<propagation::VarViewId>& inputVars) const {
    std::vector<Int> inputVals;
    inputVals.reserve(inputVars.size());
    for (const propagation::VarViewId& varId : inputVars) {
      inputVals.emplace_back(_solver->lowerBound(varId));
    }
    return inputVals;
  }

  Int increaseNextVal(const std::vector<propagation::VarViewId>& inputVars,
                      std::vector<Int>& inputVals) const {
    EXPECT_EQ(inputVars.size(), inputVals.size());
    for (Int i = static_cast<Int>(inputVals.size()) - 1; i >= 0; --i) {
      if (inputVars.at(i) == propagation::NULL_ID) {
        continue;
      }
      const propagation::VarId sourceId = _solver->sourceId(inputVars.at(i));
      if (inputVals.at(i) < _solver->upperBound(sourceId)) {
        ++inputVals.at(i);
        return i;
      }
      inputVals.at(i) = _solver->lowerBound(sourceId);
    }
    return -1;
  }

  Int increaseNextVal(const std::vector<Var>& inputVars,
                      std::vector<Int>& inputVals) {
    EXPECT_EQ(inputVars.size(), inputVals.size());
    for (Int i = static_cast<Int>(inputVals.size()) - 1; i >= 0; --i) {
      const auto vId = varId(inputVars.at(i));
      if (vId == propagation::NULL_ID) {
        continue;
      }
      const auto& vNode = varNode(inputVars.at(i));
      if (inputVals.at(i) < vNode.upperBound()) {
        for (auto valIter = vNode.constDomain()->begin();
             valIter != vNode.constDomain()->end(); ++valIter) {
          if (*valIter > inputVals.at(i)) {
            inputVals.at(i) = *valIter;
            return i;
          }
        }
        EXPECT_TRUE(false);
      }
      inputVals.at(i) = vNode.lowerBound();
    }
    return -1;
  }

  void setVarVals(const std::vector<Var>& inputVars,
                  const std::vector<Int>& vals) {
    EXPECT_EQ(inputVars.size(), vals.size());
    for (size_t i = 0; i < inputVars.size(); ++i) {
      if (varId(inputVars.at(i)) != propagation::NULL_ID) {
        _solver->setValue(_solver->sourceId(varId(inputVars.at(i))),
                          vals.at(i));
      }
    }
  }

  void setVarVals(const std::vector<propagation::VarViewId>& inputVars,
                  const std::vector<Int>& vals) const {
    EXPECT_EQ(inputVars.size(), vals.size());
    for (size_t i = 0; i < inputVars.size(); ++i) {
      if (inputVars.at(i) != propagation::NULL_ID) {
        _solver->setValue(_solver->sourceId(inputVars.at(i)), vals.at(i));
      }
    }
  }

  void expectVarVals(const std::vector<Var>& inputVars,
                     const std::vector<Int>& vals) {
    EXPECT_EQ(inputVars.size(), vals.size());
    for (size_t i = 0; i < inputVars.size(); ++i) {
      if (varId(inputVars.at(i)) != propagation::NULL_ID) {
        EXPECT_EQ(_solver->currentValue(varId(inputVars.at(i))), vals.at(i));
      }
    }
  }

  void expectVarVals(const std::vector<propagation::VarViewId>& inputVars,
                     const std::vector<Int>& vals) const {
    EXPECT_EQ(inputVars.size(), vals.size());
    for (size_t i = 0; i < inputVars.size(); ++i) {
      if (inputVars.at(i) != propagation::NULL_ID) {
        EXPECT_EQ(_solver->currentValue(_solver->sourceId(inputVars.at(i))),
                  vals.at(i));
      }
    }
  }

  void updateOutputVals(const std::vector<propagation::VarViewId>& outputVars,
                        std::vector<Int>& outputVals) const {
    EXPECT_EQ(outputVars.size(), outputVals.size());
    for (size_t i = 0; i < outputVars.size(); ++i) {
      outputVals.at(i) = _solver->currentValue(outputVars.at(i));
    }
  }

  void markOutputVar(const std::string& identifier) {
    auto& vNode = varNode(identifier);
    vNode.setIsOutputVar(true);
  }

  void markOutputVar(const Var& v) { markOutputVar(v.identifier); }
};

}  // namespace atlantis::testing
