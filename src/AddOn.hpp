#pragma once
// An add-on car can say itself what there is to click in it, and bring sounds for that. Another plugin, BlurAddOns (0.11 or
// newer), knows its files, whether the add-on is a folder or a single one.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace triggers {

/// "BlurTriggers.ini", or "audio\\door open.wav". Nothing when it isn't there, or when the car is one of the game's own.
std::optional<std::string> fileOfAddOn(std::uint32_t car, const std::string& file);

/// The names of the files in one of its folders, "animations" for example.
std::vector<std::string> folderOfAddOn(std::uint32_t car, const std::string& folder);

} // namespace triggers
