#pragma once

#include <SFML/Graphics/Color.hpp>

namespace marketlab
{
namespace ui
{
namespace theme
{

// Light "paper terminal" palette: white surfaces on a very light grey canvas,
// thin borders instead of heavy elevation, and a single blue accent. Green and
// red are reserved for financial movement so the numbers stay unambiguous.
inline const sf::Color background{0xF4, 0xF6, 0xF9};
inline const sf::Color sidebar{0xFF, 0xFF, 0xFF};
inline const sf::Color topBar{0xFF, 0xFF, 0xFF};
inline const sf::Color surface{0xFF, 0xFF, 0xFF};
inline const sf::Color surfaceRaised{0xF1, 0xF4, 0xF8}; // inputs, pressed states
inline const sf::Color surfaceHover{0xEC, 0xF0, 0xF6};
inline const sf::Color chartBackground{0xF4, 0xF8, 0xFC};
inline const sf::Color border{0xDD, 0xE3, 0xEC};
inline const sf::Color borderSoft{0xE9, 0xED, 0xF4};

inline const sf::Color textPrimary{0x14, 0x1D, 0x2C};
inline const sf::Color textSecondary{0x4B, 0x57, 0x69};
inline const sf::Color textMuted{0x5D, 0x69, 0x7C};
inline const sf::Color textDim{0x74, 0x80, 0x93};

inline const sf::Color positive{0x0F, 0x9D, 0x66};
inline const sf::Color negative{0xD2, 0x43, 0x43};
inline const sf::Color warning{0xA8, 0x6C, 0x12};
inline const sf::Color accent{0x37, 0x56, 0xE0};

/// Text and icon colour that sits on top of the solid accent / positive /
/// negative fills.
inline const sf::Color onAccent{0xFF, 0xFF, 0xFF};

/// Soft shadow tint used by card panels. Low alpha keeps the light theme flat.
inline const sf::Color shadow{0x14, 0x1D, 0x2C, 0x14};

// Translucent fills for badges, selection tints and chart areas.
inline const sf::Color positiveSoft{0x0F, 0x9D, 0x66, 0x1C};
inline const sf::Color negativeSoft{0xD2, 0x43, 0x43, 0x1C};
inline const sf::Color warningSoft{0xA8, 0x6C, 0x12, 0x22};
inline const sf::Color accentSoft{0x37, 0x56, 0xE0, 0x14};
inline const sf::Color accentArea{0x37, 0x56, 0xE0, 0x0E};

} // namespace theme
} // namespace ui
} // namespace marketlab
