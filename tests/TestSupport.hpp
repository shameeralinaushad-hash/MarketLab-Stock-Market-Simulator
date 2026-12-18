#pragma once

#include <iostream>
#include <string>

namespace marketlab
{
namespace test
{

/// Tiny assertion helpers shared by every test suite.
///
/// The executable prints one line per check and a final summary, and returns
/// a non-zero exit code when anything failed. Checks are deliberately simple
/// so the test output is readable in a report screenshot.
struct Counters
{
    int run = 0;
    int failed = 0;
};

/// One shared counter set across all translation units of the test binary.
inline Counters& counters()
{
    static Counters value;
    return value;
}

inline void check(bool condition, const std::string& label)
{
    ++counters().run;
    if (condition)
    {
        std::cout << "  [PASS] " << label << '\n';
    }
    else
    {
        ++counters().failed;
        std::cout << "  [FAIL] " << label << '\n';
    }
}

inline void checkEqual(std::size_t actual, std::size_t expected, const std::string& label)
{
    check(actual == expected, label + " (expected " + std::to_string(expected) + ", got " +
                                  std::to_string(actual) + ')');
}

/// Print the totals and return the process exit code (0 = every check passed).
inline int finish()
{
    std::cout << "\n===================================\n";
    std::cout << "Checks run: " << counters().run << ", failed: " << counters().failed << '\n';

    if (counters().failed == 0)
    {
        std::cout << "RESULT: PASS\n";
        return 0;
    }

    std::cout << "RESULT: FAIL\n";
    return 1;
}

} // namespace test
} // namespace marketlab
