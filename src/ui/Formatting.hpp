#pragma once

#include <string>

namespace marketlab
{
namespace ui
{

// Plain-text formatting used by the dashboard. These helpers deliberately do
// not depend on SFML, so the headless test executable can verify them.

/// "$100,000.00" / "-$1,234.56". Non-finite values become "n/a".
std::string formatMoney(double value);

/// "+$100.00" / "-$100.00" / "$0.00". Zero is never prefixed with a plus.
std::string formatSignedMoney(double value);

/// "$349.46" - prices use the same two-decimal grouping as money.
std::string formatPrice(double value);

/// "20,123.45" - a grouped number without a currency symbol (index points).
std::string formatNumber(double value);

/// "+20,123.45" / "-450.10".
std::string formatSignedNumber(double value);

/// "+0.35%" / "-1.20%" / "0.00%".
std::string formatSignedPercent(double value);

/// "+$1.23 (+0.35%)" - the combined movement shown in tables and headers.
std::string formatPriceChange(double change, double percent);

/// "2026-12-07" -> "Dec 07"; unknown input is returned unchanged.
std::string formatDateShort(const std::string& isoDate);

/// "2026-12-07" -> "Dec 07, 2026"; unknown input is returned unchanged.
std::string formatDateLong(const std::string& isoDate);

} // namespace ui
} // namespace marketlab
