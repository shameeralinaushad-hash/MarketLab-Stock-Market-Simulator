#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "domain/Signal.hpp"

namespace marketlab
{

/// Rule-based trend signal expressed as an explicit binary decision tree.
///
/// The tree shape (every internal node is a condition, every leaf is BUY,
/// SELL or HOLD):
///
///   root             : SMA5 > SMA20 ?
///   root yes branch  : close > SMA20 ?   yes -> BUY,  no -> HOLD
///   root no branch   : SMA5 < SMA20 ?    yes -> close < SMA20 ? yes -> SELL, no -> HOLD
///                                        no  -> HOLD (averages equal)
///
/// Evaluating the tree walks from the root, asking one condition at a time.
/// Fewer than 20 observations short-circuits to HOLD before the walk, because
/// SMA20 cannot be computed.
///
/// This is an educational rule, not a prediction of future returns.
class SignalDecisionTree
{
public:
    /// Rule 1 of the project specification: at least 20 closes are required.
    static constexpr std::size_t minimumObservations = 20;

    SignalDecisionTree();
    ~SignalDecisionTree();

    // The tree owns unique_ptr nodes and is intentionally static after
    // construction; copying is disabled to keep single ownership obvious.
    SignalDecisionTree(const SignalDecisionTree&) = delete;
    SignalDecisionTree& operator=(const SignalDecisionTree&) = delete;

    /// Evaluate the rule. `observationCount` decides whether the tree may run;
    /// below 20 the result is always HOLD with an insufficient-history
    /// explanation. `sma5`/`sma20` are the averages the caller computed from
    /// the latest closes.
    Signal evaluate(std::size_t observationCount, double lastClose, double sma5,
                    double sma20) const;

private:
    enum class Rule
    {
        Sma5AboveSma20,
        CloseAboveSma20,
        Sma5BelowSma20,
        CloseBelowSma20
    };

    struct Node
    {
        bool isLeaf = false;
        Rule rule = Rule::Sma5AboveSma20; ///< Only meaningful for internal nodes.
        SignalType leafSignal = SignalType::Hold;
        std::string leafExplanation;
        std::unique_ptr<Node> whenTrue;
        std::unique_ptr<Node> whenFalse;
    };

    static std::unique_ptr<Node> makeCondition(Rule rule, std::unique_ptr<Node> whenTrue,
                                               std::unique_ptr<Node> whenFalse);
    static std::unique_ptr<Node> makeLeaf(SignalType signal, std::string explanation);

    /// Recursive walk: evaluate the condition, record the checked rule in
    /// `steps`, then follow the matching child.
    static Signal traverse(const Node& node, double lastClose, double sma5, double sma20,
                           std::vector<std::string>& steps);

    /// Human-readable numbers appended to every explanation.
    static std::string describeValues(double lastClose, double sma5, double sma20);

    std::unique_ptr<Node> root_;
};

} // namespace marketlab
