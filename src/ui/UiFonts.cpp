#include "ui/UiFonts.hpp"

#include <filesystem>
#include <string>

namespace marketlab
{
namespace ui
{

namespace
{

const char* const assetDirectories[] = {
    "assets/fonts",
    "../assets/fonts",
    "../../assets/fonts",
};

const char* const systemFonts[] = {
    "C:/Windows/Fonts/segoeui.ttf",
    "C:/Windows/Fonts/arial.ttf",
};

bool fileExists(const std::filesystem::path& path)
{
    std::error_code ignored;
    return std::filesystem::exists(path, ignored);
}

} // namespace

bool UiFonts::load(std::string& errorMessage)
{
    errorMessage.clear();
    if (loaded_)
    {
        return true;
    }

    // Preferred: the bundled Noto Sans family. Medium and SemiBold fall back to
    // Regular if a weight file is missing, so the UI never renders blank text.
    for (const char* directory : assetDirectories)
    {
        const std::filesystem::path base(directory);
        const std::filesystem::path regularPath = base / "NotoSans-Regular.ttf";
        if (!fileExists(regularPath))
        {
            continue;
        }
        if (!regular_.openFromFile(regularPath))
        {
            continue;
        }

        if (!medium_.openFromFile(base / "NotoSans-Medium.ttf"))
        {
            (void)medium_.openFromFile(regularPath);
        }
        if (!semibold_.openFromFile(base / "NotoSans-SemiBold.ttf"))
        {
            (void)semibold_.openFromFile(regularPath);
        }

        source_ = base.string();
        loaded_ = true;
        return true;
    }

    // Fallback: a font that ships with Windows. The same file is loaded into all
    // three weights; text still renders, it is simply less distinct.
    for (const char* fontPath : systemFonts)
    {
        if (!fileExists(fontPath))
        {
            continue;
        }
        if (!regular_.openFromFile(fontPath))
        {
            continue;
        }

        (void)medium_.openFromFile(fontPath);
        (void)semibold_.openFromFile(fontPath);
        source_ = fontPath;
        loaded_ = true;
        return true;
    }

    errorMessage =
        "No usable font found. Expected assets/fonts/NotoSans-Regular.ttf next to the executable.";
    return false;
}

} // namespace ui
} // namespace marketlab
