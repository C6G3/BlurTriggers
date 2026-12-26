#include "AddOn.hpp"

#include <windows.h>

#include <algorithm>

namespace triggers {

std::optional<std::string> fileOfAddOn(std::uint32_t car, const std::string& file)
{
    using Read = int(__cdecl*)(int car, const char* file, char* buffer, int room); // returns how long it is, or -1
    constexpr int kMost = 8'000'000;
    const HMODULE plugin = GetModuleHandleW(L"BlurAddOns.asi");
    const auto read = plugin != nullptr ? reinterpret_cast<Read>(GetProcAddress(plugin, "BlurAddOnsRead")) : nullptr;
    const int number = static_cast<int>(car), length = read != nullptr ? read(number, file.c_str(), nullptr, 0) : -1;
    if (length < 0 || length > kMost)
        return std::nullopt;
    std::string content(static_cast<std::size_t>(length), '\0');
    const int now = read(number, file.c_str(), content.data(), length); // somebody may have written to it meanwhile
    content.resize(static_cast<std::size_t>(std::clamp(now, 0, length)));
    return content;
}

} // namespace triggers
