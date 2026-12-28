#include "AddOn.hpp"

#include <windows.h>

#include <algorithm>
#include <sstream>

namespace triggers {
namespace {

/// Both functions of BlurAddOns work in the same way: they give as much as there is room for, and return how long all of it is, or -1.
std::optional<std::string> ask(const char* function, std::uint32_t car, const std::string& what)
{
    using Give = int(__cdecl*)(int car, const char* what, char* buffer, int room);
    constexpr int kMost = 8'000'000;
    const HMODULE plugin = GetModuleHandleW(L"BlurAddOns.asi");
    const auto give = plugin != nullptr ? reinterpret_cast<Give>(GetProcAddress(plugin, function)) : nullptr;
    const int number = static_cast<int>(car), length = give != nullptr ? give(number, what.c_str(), nullptr, 0) : -1;
    if (length < 0 || length > kMost)
        return std::nullopt;
    std::string content(static_cast<std::size_t>(length), '\0');
    const int now = give(number, what.c_str(), content.data(), length); // somebody may have written to it meanwhile
    content.resize(static_cast<std::size_t>(std::clamp(now, 0, length)));
    return content;
}

} // namespace

std::optional<std::string> fileOfAddOn(std::uint32_t car, const std::string& file) { return ask("BlurAddOnsRead", car, file); }

std::vector<std::string> folderOfAddOn(std::uint32_t car, const std::string& folder)
{
    std::istringstream list(ask("BlurAddOnsList", car, folder).value_or(""));
    std::vector<std::string> names;
    for (std::string name; std::getline(list, name);)
        if (!name.empty())
            names.push_back(name);
    return names;
}

std::optional<PartName> partCalled(std::string_view text)
{
    if (const std::optional<PartName> part = partNamed(text))
        return part;
    using Numbers = int(__cdecl*)(const char* name);
    const HMODULE plugin = GetModuleHandleW(L"BlurAddOns.asi");
    const auto numbersOf = plugin != nullptr ? reinterpret_cast<Numbers>(GetProcAddress(plugin, "BlurAddOnsPart")) : nullptr;
    const std::string name(text);
    const int numbers = numbersOf != nullptr ? numbersOf(name.c_str()) : -1;
    if (numbers < 0)
        return std::nullopt;
    const PartName part{numbers / 256, numbers % 256};
    callIt(part, name);
    return part;
}

} // namespace triggers
