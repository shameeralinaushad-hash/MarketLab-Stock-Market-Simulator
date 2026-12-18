// Unit tests for SignalDecisionTree: the insufficient-history guard and every
// branch of the SMA5 / SMA20 / latest-close rule.

#include <string>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "structures/SignalDecisionTree.hpp"

namespace marketlab
{
namespace test
{

void runDecisionTreeTests()
{
    std::cout << "\n[Suite] SignalDecisionTree\n";

    SignalDecisionTree tree;

    // Rule 1: fewer than 20 observations.
    Signal insufficient = tree.evaluate(19, 100.0, 110.0, 100.0);
    check(insufficient.type == SignalType::Hold,
          "19 observations return HOLD regardless of the averages");
    check(insufficient.explanation.find("19") != std::string::npos,
          "the explanation mentions the available observation count");
    check(insufficient.explanation.find("20") != std::string::npos,
          "the explanation mentions the 20-observation minimum");
    check(insufficient.sma20 == 0.0, "SMA20 is reported as 0 when it cannot be computed");

    check(insufficient.steps.size() == 1 &&
              insufficient.steps.front().find("guard") != std::string::npos,
          "the insufficient-history guard records a single decision step");

    Signal zeroHistory = tree.evaluate(0, 0.0, 0.0, 0.0);
    check(zeroHistory.type == SignalType::Hold, "zero observations return HOLD");

    // BUY: SMA5 > SMA20 and close > SMA20.
    Signal buy = tree.evaluate(20, 120.0, 110.0, 100.0);
    check(buy.type == SignalType::Buy, "SMA5 above SMA20 and close above SMA20 returns BUY");
    check(buy.sma5 == 110.0 && buy.sma20 == 100.0, "BUY carries the SMA values that were used");
    check(buy.explanation.find("SMA5") != std::string::npos,
          "BUY explanation mentions the indicators");
    check(buy.explanation.find("110.00") != std::string::npos,
          "BUY explanation shows the SMA5 value");
    check(buy.explanation.find("120.00") != std::string::npos,
          "BUY explanation shows the latest close");
    check(buy.steps.size() == 4 &&
              buy.steps[0].find(">= 20 -> tree runs") != std::string::npos &&
              buy.steps[1].find("SMA5 110.00 > SMA20 100.00 -> true") != std::string::npos &&
              buy.steps[2].find("Close 120.00 > SMA20 100.00 -> true") != std::string::npos &&
              buy.steps[3] == "Leaf -> BUY",
          "BUY records the guard, both true branches and the BUY leaf");

    // SELL: SMA5 < SMA20 and close < SMA20.
    Signal sell = tree.evaluate(25, 80.0, 90.0, 100.0);
    check(sell.type == SignalType::Sell, "SMA5 below SMA20 and close below SMA20 returns SELL");
    check(sell.explanation.find("downward") != std::string::npos,
          "SELL explanation describes the downward trend");
    check(sell.steps.size() == 5 &&
              sell.steps[1].find("SMA5 90.00 > SMA20 100.00 -> false") != std::string::npos &&
              sell.steps[2].find("SMA5 90.00 < SMA20 100.00 -> true") != std::string::npos &&
              sell.steps[3].find("Close 80.00 < SMA20 100.00 -> true") != std::string::npos &&
              sell.steps[4] == "Leaf -> SELL",
          "SELL records the false root, both true right branches and the SELL leaf");

    // Mixed conditions.
    Signal holdCloseBelow = tree.evaluate(25, 95.0, 110.0, 100.0);
    check(holdCloseBelow.type == SignalType::Hold,
          "SMA5 above SMA20 but close below SMA20 returns HOLD");
    check(holdCloseBelow.steps.size() == 4 &&
              holdCloseBelow.steps[1].find("-> true") != std::string::npos &&
              holdCloseBelow.steps[2].find("Close 95.00 > SMA20 100.00 -> false") !=
                  std::string::npos &&
              holdCloseBelow.steps[3] == "Leaf -> HOLD",
          "mixed uptrend records the true root, the failed close test and the HOLD leaf");

    Signal holdCloseAbove = tree.evaluate(25, 105.0, 90.0, 100.0);
    check(holdCloseAbove.type == SignalType::Hold,
          "SMA5 below SMA20 but close above SMA20 returns HOLD");
    check(holdCloseAbove.steps.size() == 5 &&
              holdCloseAbove.steps[1].find("SMA5 90.00 > SMA20 100.00 -> false") !=
                  std::string::npos &&
              holdCloseAbove.steps[2].find("SMA5 90.00 < SMA20 100.00 -> true") !=
                  std::string::npos &&
              holdCloseAbove.steps[3].find("Close 105.00 < SMA20 100.00 -> false") !=
                  std::string::npos &&
              holdCloseAbove.steps[4] == "Leaf -> HOLD",
          "mixed downtrend records the right-hand path and the HOLD leaf");

    // Close exactly on SMA20 is neither above nor below.
    Signal closeOnAverage = tree.evaluate(25, 100.0, 110.0, 100.0);
    check(closeOnAverage.type == SignalType::Hold,
          "a close exactly on SMA20 is not a BUY");

    // Equal averages.
    Signal equal = tree.evaluate(25, 100.0, 100.0, 100.0);
    check(equal.type == SignalType::Hold, "equal averages return HOLD");
    check(equal.explanation.find("flat") != std::string::npos,
          "equal-averages explanation describes a flat trend");

    // Boundary: exactly 20 observations is enough for the tree to run.
    Signal exactlyTwenty = tree.evaluate(20, 120.0, 110.0, 100.0);
    check(exactlyTwenty.type == SignalType::Buy, "exactly 20 observations are enough for BUY");

    // The tree is deterministic: the same inputs give the same answer.
    Signal repeat = tree.evaluate(20, 120.0, 110.0, 100.0);
    check(repeat.type == exactlyTwenty.type &&
              repeat.explanation == exactlyTwenty.explanation &&
              repeat.steps == exactlyTwenty.steps,
          "repeated evaluation is deterministic");
}

} // namespace test
} // namespace marketlab
