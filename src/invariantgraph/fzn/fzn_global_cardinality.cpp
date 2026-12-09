#include "atlantis/invariantgraph/fzn/fzn_global_cardinality.hpp"

#include "../parseHelper.hpp"
#include "./fznHelper.hpp"
#include "atlantis/exceptions/exceptions.hpp"
#include "atlantis/invariantgraph/fznInvariantGraph.hpp"
#include "atlantis/invariantgraph/invariantNodes/globalCardinalityNode.hpp"
#include "atlantis/invariantgraph/varNode.hpp"
#include "atlantis/invariantgraph/violationInvariantNodes/arrayBoolAndNode.hpp"
#include "atlantis/invariantgraph/violationInvariantNodes/boolRelNode.hpp"
#include "atlantis/invariantgraph/violationInvariantNodes/intRelNode.hpp"
#include "atlantis/utils/domains.hpp"

namespace atlantis::invariantgraph::fzn {

static void checkInputs(const std::vector<Int>& cover,
                        const std::shared_ptr<fznparser::IntVarArray>& counts) {
  if (cover.size() != counts->size()) {
    throw FznArgumentException(
        "fzn_global_cardinality: cover and counts must have the same "
        "size");
  }
}

bool fzn_global_cardinality(
    FznInvariantGraph& graph,
    const std::shared_ptr<fznparser::IntVarArray>& inputs,
    std::vector<Int>&& cover,
    const std::shared_ptr<fznparser::IntVarArray>& counts) {
  checkInputs(cover, counts);

  graph.addInvariantNode(std::make_shared<GlobalCardinalityNode>(
      graph, graph.retrieveVarNodes(inputs), std::move(cover),
      graph.retrieveVarNodes(counts)));
  return true;
}

bool fzn_global_cardinality_reif(
    FznInvariantGraph& graph,
    const std::shared_ptr<fznparser::IntVarArray>& inputs,
    std::vector<Int>&& cover,
    const std::shared_ptr<fznparser::IntVarArray>& counts,
    const fznparser::BoolArg& reified) {
  checkInputs(cover, counts);
  if (cover.empty()) {
    graph.addInvariantNode(std::make_shared<BoolRelNode>(
        graph, graph.retrieveVarNode(reified), RelationType::REL_TYPE_EQ,
        graph.retrieveBoolVarNode(true)));
    return true;
  }
  if (reified.isFixed() && reified.toParameter()) {
    return fzn_global_cardinality(graph, inputs, std::move(cover), counts);
  }

  const std::vector<std::shared_ptr<VarNode>> countVarNodeIds =
      graph.retrieveVarNodes(counts);
  std::vector<std::shared_ptr<VarNode>> outputVarNodes;
  std::vector<std::shared_ptr<VarNode>> binaryOutputVarNodeIds;
  outputVarNodes.reserve(counts->size());
  binaryOutputVarNodeIds.reserve(counts->size());
  for (size_t i = 0; i < counts->size(); ++i) {
    outputVarNodes.emplace_back(
        graph
            .retrieveIntVarNode(std::make_shared<SearchDomain>(
                                    0, static_cast<Int>(inputs->size())),
                                DomainType::DOM_NONE)
            .ptr());
    binaryOutputVarNodeIds.emplace_back(graph.retrieveBoolVarNode().ptr());
  }

  graph.addInvariantNode(std::make_shared<GlobalCardinalityNode>(
      graph, graph.retrieveVarNodes(inputs), std::move(cover),
      std::vector(outputVarNodes)));

  for (size_t i = 0; i < counts->size(); ++i) {
    graph.addInvariantNode(std::make_shared<IntRelNode>(
        graph, *outputVarNodes.at(i), RelationType::REL_TYPE_EQ,
        *countVarNodeIds.at(i), *binaryOutputVarNodeIds.at(i)));
  }

  graph.addInvariantNode(std::make_shared<ArrayBoolAndNode>(
      graph, std::move(binaryOutputVarNodeIds),
      graph.retrieveVarNode(reified)));
  return true;
}

bool fzn_global_cardinality(FznInvariantGraph& graph,
                            const fznparser::Constraint& constraint) {
  if (constraint.identifier() != "fzn_global_cardinality" &&
      constraint.identifier() != "fzn_global_cardinality_reif") {
    return false;
  }

  const bool isReified = constraintIdentifierIsReified(constraint);
  verifyNumArguments(constraint, isReified ? 4 : 3);
  FZN_CONSTRAINT_ARRAY_TYPE_CHECK(constraint, 0, fznparser::IntVarArray, true);
  FZN_CONSTRAINT_ARRAY_TYPE_CHECK(constraint, 1, fznparser::IntVarArray, false);
  FZN_CONSTRAINT_ARRAY_TYPE_CHECK(constraint, 2, fznparser::IntVarArray, true);
  std::vector<Int> cover =
      getArgArray<fznparser::IntVarArray>(constraint.arguments().at(1))
          ->toParVector();
  if (!isReified) {
    return fzn_global_cardinality(
        graph,
        getArgArray<fznparser::IntVarArray>(constraint.arguments().at(0)),
        std::move(cover),
        getArgArray<fznparser::IntVarArray>(constraint.arguments().at(2)));
  }
  FZN_CONSTRAINT_TYPE_CHECK(constraint, 3, fznparser::BoolArg, true);
  return fzn_global_cardinality_reif(
      graph, getArgArray<fznparser::IntVarArray>(constraint.arguments().at(0)),
      std::move(cover),
      getArgArray<fznparser::IntVarArray>(constraint.arguments().at(2)),
      std::get<fznparser::BoolArg>(constraint.arguments().at(3)));
}

}  // namespace atlantis::invariantgraph::fzn
