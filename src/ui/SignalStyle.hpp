#pragma once

#include <SFML/Graphics.hpp>

#include "domain/Signal.hpp"
#include "ui/Draw.hpp"
#include "ui/Layout.hpp"
#include "ui/Theme.hpp"
#include "ui/UiFonts.hpp"

namespace marketlab
{
namespace ui
{

/// Shared colour language for decision-tree outcomes: green BUY, red SELL,
/// amber HOLD. Used by the chart signal footer and the Signals page so the
/// same outcome never changes colour between screens.
inline sf::Color signalColor(SignalType type)
{
    switch (type)
    {
    case SignalType::Buy:
        return theme::positive;
    case SignalType::Sell:
        return theme::negative;
    case SignalType::Hold:
        return theme::warning;
    }
    return theme::warning;
}

inline sf::Color signalFill(SignalType type)
{
    switch (type)
    {
    case SignalType::Buy:
        return theme::positiveSoft;
    case SignalType::Sell:
        return theme::negativeSoft;
    case SignalType::Hold:
        return theme::warningSoft;
    }
    return theme::warningSoft;
}

/// Rounded BUY / HOLD / SELL badge using the shared outcome palette.
inline void drawSignalBadge(sf::RenderTarget& target, const UiFonts& fonts, SignalType type,
                            const Rect& area, unsigned int textSize = 9)
{
    draw::pill(target, fonts.semibold(), toString(type), area, signalFill(type), signalColor(type),
               textSize);
}

} // namespace ui
} // namespace marketlab
