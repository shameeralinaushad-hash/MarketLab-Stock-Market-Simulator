#pragma once

#include <string>

#include <SFML/Graphics/Font.hpp>

namespace marketlab
{
namespace ui
{

/// Loads the three font weights used by the dashboard.
///
/// The bundled family is Noto Sans (SIL Open Font License 1.1), stored under
/// assets/fonts with its license file. If the asset folder cannot be found the
/// loader falls back to a Windows system font, so the UI still opens when the
/// program is launched from an unusual directory.
class UiFonts
{
public:
    /// Try the bundled family, then the system fallback. Returns false only when
    /// no usable font exists, and fills `errorMessage` in that case.
    bool load(std::string& errorMessage);

    bool isLoaded() const { return loaded_; }
    const std::string& source() const { return source_; }

    const sf::Font& regular() const { return regular_; }
    const sf::Font& medium() const { return medium_; }
    const sf::Font& semibold() const { return semibold_; }

private:
    sf::Font regular_;
    sf::Font medium_;
    sf::Font semibold_;
    std::string source_;
    bool loaded_ = false;
};

} // namespace ui
} // namespace marketlab
