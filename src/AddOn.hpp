#pragma once
// An add-on car can say itself what there is to click in it, and bring sounds for that. Another plugin, BlurAddOns (0.11 or
// newer), knows its files, whether the add-on is a folder or a single one.

#include <cstdint>
#include <optional>
#include <string>

namespace triggers {

/// "BlurTriggers.ini", or "trigger sounds\\door open.wav". Nothing when it isn't there, or when the car is one of the game's own.
std::optional<std::string> fileOfAddOn(std::uint32_t car, const std::string& file);

} // namespace triggers
