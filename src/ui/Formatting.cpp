#include "ui/Formatting.hpp"

#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>

namespace marketlab
{
namespace ui
{

namespace
{

const char* const monthNames[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

/// Insert thousands separators into a non-negative integer.
std::string groupInteger(long long value)
{
    const std::string digits = std::to_string(value);
    std::string grouped;
    grouped.reserve(digits.size() + digits.size() / 3);

    for (std::size_t i = 0; i < digits.size(); ++i)
    {
        if (i > 0 && (digits.size() - i) % 3 == 0)
        {
            grouped += ',';
        }
        grouped += digits[i];
    }
    return grouped;
}

/// Convert a finite amount to whole cents without losing the sign.
bool toCents(double value, long long& cents)
{
    if (!std::isfinite(value))
    {
        return false;
    }
    // Keep the range far away from long long overflow.
    if (std::fabs(value) > 1.0e15)
    {
        return false;
    }
    cents = std::llround(value * 100.0);
    return true;
}

/// Parse a strict "YYYY-MM-DD" date, returning false for anything else.
bool parseIsoDate(const std::string& text, int& year, int& month, int& day)
{
    if (text.size() != 10 || text[4] != '-' || text[7] != '-')
    {
        return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (i == 4 || i == 7) continue;
        if (text[i] < '0' || text[i] > '9') return false;
    }

    year = (text[0] - '0') * 1000 + (text[1] - '0') * 100 + (text[2] - '0') * 10 +
           (text[3] - '0');
    month = (text[5] - '0') * 10 + (text[6] - '0');
    day = (text[8] - '0') * 10 + (text[9] - '0');

    if (month < 1 || month > 12 || day < 1 || day > 31) return false;
    return true;
}

} // namespace

namespace
{

std::string formatAmount(double value, bool currency)
{
    long long cents = 0;
    if (!toCents(value, cents))
    {
        return "n/a";
    }

    const bool negative = cents < 0;
    const long long absolute = negative ? -cents : cents;
    const long long whole = absolute / 100;
    const long long fraction = absolute % 100;

    std::ostringstream text;
    if (currency)
    {
        text << (negative ? "-$" : "$");
    }
    else if (negative)
    {
        text << '-';
    }
    text << groupInteger(whole) << '.' << std::setw(2) << std::setfill('0') << fraction;
    return text.str();
}

} // namespace

std::string formatMoney(double value)
{
    return formatAmount(value, true);
}

std::string formatSignedMoney(double value)
{
    long long cents = 0;
    if (!toCents(value, cents))
    {
        return "n/a";
    }
    if (cents > 0)
    {
        return "+" + formatMoney(value);
    }
    return formatMoney(value);
}

std::string formatPrice(double value)
{
    return formatMoney(value);
}

std::string formatNumber(double value)
{
    return formatAmount(value, false);
}

std::string formatSignedNumber(double value)
{
    long long cents = 0;
    if (!toCents(value, cents))
    {
        return "n/a";
    }
    if (cents > 0)
    {
        return "+" + formatNumber(value);
    }
    return formatNumber(value);
}

std::string formatSignedPercent(double value)
{
    if (!std::isfinite(value))
    {
        return "n/a";
    }

    double rounded = std::round(value * 100.0) / 100.0;
    if (std::fabs(rounded) < 0.005)
    {
        rounded = 0.0;
    }

    std::ostringstream text;
    if (rounded > 0.0)
    {
        text << '+';
    }
    text << std::fixed << std::setprecision(2) << rounded << '%';
    return text.str();
}

std::string formatPriceChange(double change, double percent)
{
    return formatSignedMoney(change) + " (" + formatSignedPercent(percent) + ')';
}

std::string formatDateShort(const std::string& isoDate)
{
    int year = 0;
    int month = 0;
    int day = 0;
    if (!parseIsoDate(isoDate, year, month, day))
    {
        return isoDate;
    }

    std::ostringstream text;
    text << monthNames[month - 1] << ' ' << std::setw(2) << std::setfill('0') << day;
    return text.str();
}

std::string formatDateLong(const std::string& isoDate)
{
    int year = 0;
    int month = 0;
    int day = 0;
    if (!parseIsoDate(isoDate, year, month, day))
    {
        return isoDate;
    }

    std::ostringstream text;
    text << monthNames[month - 1] << ' ' << std::setw(2) << std::setfill('0') << day
         << ", " << year;
    return text.str();
}

} // namespace ui
} // namespace marketlab
