#pragma once
// Clips and sounds of the tree in which BlurAddOns has the files of all add-ons (BlurFiles.hpp). Below "animations" and "audio" everybody finds those of
// an add-on by its name, "animations\\roadster\\roof.cycle", and those out of the player's folder BlurTriggers without one. When there is no tree, or in an
// online session, all of these say "nothing".

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace triggers::shared {

inline constexpr std::string_view kClips = "animations", kSounds = "audio";

/// Puts the player's folder with clips and sounds into the tree. False when BlurAddOns isn't there yet.
bool mount(const std::filesystem::path& folder);

/// What the add-on that brings this car is called in there. Empty when none does.
std::string addOnOf(std::uint32_t car);

/// The name with its ending, ".cycle" or ".wav", which people may leave out.
std::string withEnding(std::string_view kind, const std::string& name);
/// Whether it is a name and nothing else: no folder, and no add-on in front of it.
bool isPlain(std::string_view name);

/// A clip or a sound that somebody asks for by this name. In small letters: "roof.cycle" when that alone means it for a car of the add-on `addOn`, and
/// otherwise its whole place. So one that is asked for in two ways is still the same one. A plain name also comes back when there is no such file.
std::string keyOf(std::string_view kind, const std::string& name, const std::string& addOn);

/// `name` can be a key, too.
bool isThere(std::string_view kind, const std::string& name, const std::string& addOn);
std::optional<std::string> contentOf(std::string_view kind, const std::string& name, const std::string& addOn);

/// "there is no clip roof.cycle: it is neither in the folder animations of the add-on roadster nor in C:\\...\\BlurTriggers"
std::string whyNot(std::string_view kind, const std::string& name, const std::string& addOn, const std::filesystem::path& folder);

} // namespace triggers::shared
