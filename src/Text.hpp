#pragma once
// Names of files and of triggers are the same in small and in capital letters.

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>

namespace triggers {

inline std::string lowered(std::string text)
{
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

} // namespace triggers
