#pragma once
// An add-on car can say itself what there is to click in it, and bring sounds for that. Another plugin, BlurAddOns (0.11 or
// newer), knows its files, whether the add-on is a folder or a single one.

#include "Parts.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace triggers {

/// "BlurTriggers.json", or "audio\\door open.wav". Nothing when it isn't there, or when the car is one of the game's own.
std::optional<std::string> fileOfAddOn(std::uint32_t car, const std::string& file);

/// The names of the files in one of its folders, "animations" for example.
std::vector<std::string> folderOfAddOn(std::uint32_t car, const std::string& folder);

/// A part by its name: one of the game's, or one that only add-on cars have: "Engine Block", "e_Needle_Speed". For those it takes BlurAddOns
/// 0.15 or newer.
std::optional<PartName> partCalled(std::string_view text);

} // namespace triggers
