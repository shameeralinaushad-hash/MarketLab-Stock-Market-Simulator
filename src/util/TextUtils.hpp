#pragma once

#include <cctype>
#include <string>

namespace marketlab
{

/// Remove leading and trailing whitespace. Used while parsing CSV fields.
inline std::string trim(const std::string& text)
{
    std::size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0)
    {
        ++begin;
    }

    std::size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
    {
        --end;
    }

    return text.substr(begin, end - begin);
}

/// Uppercase a copy of the text so ticker comparisons are case-insensitive.
inline std::string toUpper(std::string text)
{
    for (char& character : text)
    {
        character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    }
    return text;
}

} // namespace marketlab
