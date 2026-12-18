#include "structures/SignalDecisionTree.hpp"

#include <iomanip>
#include <sstream>
#include <utility>

namespace marketlab
{

namespace
{

/// Two-decimal value used inside one recorded decision step.
std::string stepValue(double value)
{
    std::ostringstream text;
    text << std::fixed << std::setprecision(2) << value;
    return text.str();
}

} // namespace

SignalDecisionTree::SignalDecisionTree()
{
    // Leaves first, then the internal nodes that point at them.
    auto buy = makeLeaf(SignalType::Buy,
                        "SMA5 is above SMA20 and the latest close is above SMA20: upward trend.");
    auto holdAbove = makeLeaf(
        SignalType::Hold,
        "SMA5 is above SMA20, but the latest close has not held above SMA20: mixed trend.");
    auto closeAboveTest =
        makeCondition(Rule::CloseAboveSma20, std::move(buy), std::move(holdAbove));

    auto sell = makeLeaf(SignalType::Sell,
                         "SMA5 is below SMA20 and the latest close is below SMA20: downward trend.");
    auto holdBelow = makeLeaf(
        SignalType::Hold,
        "SMA5 is below SMA20, but the latest close has not fallen below SMA20: mixed trend.");
    auto closeBelowTest =
        makeCondition(Rule::CloseBelowSma20, std::move(sell), std::move(holdBelow));

    // When SMA5 is not above SMA20 the right branch distinguishes "below"
    // from "equal". Equal averages fall straight through to HOLD.
    auto holdEqual = makeLeaf(SignalType::Hold, "SMA5 equals SMA20: the trend is flat.");
    auto belowTest =
        makeCondition(Rule::Sma5BelowSma20, std::move(closeBelowTest), std::move(holdEqual));

    root_ = makeCondition(Rule::Sma5AboveSma20, std::move(closeAboveTest), std::move(belowTest));
}

SignalDecisionTree::~SignalDecisionTree() = default;

std::unique_ptr<SignalDecisionTree::Node> SignalDecisionTree::makeCondition(
    Rule rule, std::unique_ptr<Node> whenTrue, std::unique_ptr<Node> whenFalse)
{
    auto node = std::make_unique<Node>();
    node->isLeaf = false;
    node->rule = rule;
    node->whenTrue = std::move(whenTrue);
    node->whenFalse = std::move(whenFalse);
    return node;
}

std::unique_ptr<SignalDecisionTree::Node> SignalDecisionTree::makeLeaf(
    SignalType signal, std::string explanation)
{
    auto node = std::make_unique<Node>();
    node->isLeaf = true;
    node->leafSignal = signal;
    node->leafExplanation = std::move(explanation);
    return node;
}

Signal SignalDecisionTree::evaluate(std::size_t observationCount, double lastClose, double sma5,
                                    double sma20) const
{
    Signal result;
    result.sma5 = sma5;
    result.sma20 = sma20;

    // Rule 1 is a guard, not a tree node: without 20 closes there is no SMA20
    // to compare against, so the evaluation stops here.
    if (observationCount < minimumObservations)
    {
        result.type = SignalType::Hold;
        result.sma20 = 0.0;
        result.explanation = "Only " + std::to_string(observationCount) +
                             " observations are available; at least " +
                             std::to_string(minimumObservations) +
                             " are required for a trend, so the signal is HOLD.";
        result.steps.push_back("Observations " + std::to_string(observationCount) + " < " +
                               std::to_string(minimumObservations) + " -> HOLD (guard)");
        return result;
    }

    std::vector<std::string> steps;
    steps.push_back("Observations " + std::to_string(observationCount) + " >= " +
                    std::to_string(minimumObservations) + " -> tree runs");
    result = traverse(*root_, lastClose, sma5, sma20, steps);
    result.sma5 = sma5;
    result.sma20 = sma20;
    result.steps = std::move(steps);
    result.explanation += ' ' + describeValues(lastClose, sma5, sma20);
    return result;
}

Signal SignalDecisionTree::traverse(const Node& node, double lastClose, double sma5, double sma20,
                                    std::vector<std::string>& steps)
{
    if (node.isLeaf)
    {
        Signal leaf;
        leaf.type = node.leafSignal;
        leaf.explanation = node.leafExplanation;
        steps.push_back(std::string("Leaf -> ") + toString(node.leafSignal));
        return leaf;
    }

    bool conditionMet = false;
    switch (node.rule)
    {
    case Rule::Sma5AboveSma20:
        conditionMet = sma5 > sma20;
        steps.push_back("SMA5 " + stepValue(sma5) + " > SMA20 " + stepValue(sma20) +
                        (conditionMet ? " -> true" : " -> false"));
        break;
    case Rule::CloseAboveSma20:
        conditionMet = lastClose > sma20;
        steps.push_back("Close " + stepValue(lastClose) + " > SMA20 " + stepValue(sma20) +
                        (conditionMet ? " -> true" : " -> false"));
        break;
    case Rule::Sma5BelowSma20:
        conditionMet = sma5 < sma20;
        steps.push_back("SMA5 " + stepValue(sma5) + " < SMA20 " + stepValue(sma20) +
                        (conditionMet ? " -> true" : " -> false"));
        break;
    case Rule::CloseBelowSma20:
        conditionMet = lastClose < sma20;
        steps.push_back("Close " + stepValue(lastClose) + " < SMA20 " + stepValue(sma20) +
                        (conditionMet ? " -> true" : " -> false"));
        break;
    }

    return traverse(conditionMet ? *node.whenTrue : *node.whenFalse, lastClose, sma5, sma20,
                    steps);
}

std::string SignalDecisionTree::describeValues(double lastClose, double sma5, double sma20)
{
    std::ostringstream text;
    text << std::fixed << std::setprecision(2);
    text << "(SMA5 " << sma5 << ", SMA20 " << sma20 << ", last close " << lastClose << ')';
    return text.str();
}

} // namespace marketlab
