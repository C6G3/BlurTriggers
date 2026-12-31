#include "Shared.hpp"

#include "BlurFiles.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <vector>

namespace triggers::shared {
namespace {

constexpr char kInto = '\\'; ///< between the folders of the tree

std::string lowered(std::string text)
{
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::optional<std::string> placeOf(std::string_view kind, const std::string& name, const std::string& addOn)
{
    return blurfiles::find(std::string(kind), withEnding(kind, name), addOn);
}

/// What stands behind the last folder.
std::string lastPart(const std::string& name) { return name.substr(name.find_last_of("\\/") + 1); }

} // namespace

bool mount(const std::filesystem::path& folder)
{
    const bool hasClips = blurfiles::mount(std::string(kClips), folder), hasSounds = blurfiles::mount(std::string(kSounds), folder);
    return hasClips && hasSounds;
}

std::string addOnOf(std::uint32_t car) { return blurfiles::ofCar(static_cast<int>(car)).value_or(""); }

std::string withEnding(std::string_view kind, const std::string& name)
{
    const std::string ending = kind == kClips ? ".cycle" : ".wav";
    return name.empty() || lowered(name).ends_with(ending) ? name : name + ending;
}

bool isPlain(std::string_view name) { return !name.empty() && name.find_first_of("\\/:") == std::string_view::npos; }

std::string keyOf(std::string_view kind, const std::string& name, const std::string& addOn)
{
    const std::string whole = lowered(withEnding(kind, name));
    if (isPlain(whole))
        return whole;
    const std::optional<std::string> place = placeOf(kind, whole, addOn);
    if (!place)
        return whole;
    const std::string last = lastPart(whole);
    const std::optional<std::string> meant = placeOf(kind, last, addOn);
    return meant && lowered(*meant) == lowered(*place) ? last : lowered(*place);
}

bool isThere(std::string_view kind, const std::string& name, const std::string& addOn) { return placeOf(kind, name, addOn).has_value(); }

std::optional<std::string> contentOf(std::string_view kind, const std::string& name, const std::string& addOn)
{
    const std::optional<std::string> place = placeOf(kind, name, addOn);
    const std::optional<std::vector<char>> content = place ? blurfiles::read(*place) : std::nullopt;
    return content ? std::optional(std::string(content->begin(), content->end())) : std::nullopt;
}

std::string whyNot(std::string_view kind, const std::string& name, const std::string& addOn, const std::filesystem::path& folder)
{
    std::string file = withEnding(kind, name);
    const std::string what = std::format("there is no {} {}", kind == kClips ? "clip" : "sound", file);
    if (const std::string small = lowered(file); small.starts_with(std::string(kind) + "/") || small.starts_with(std::string(kind) + kInto))
        file.erase(0, kind.size() + 1); // "animations/roof.cycle" is looked for where "roof.cycle" is
    std::string why;
    if (const std::size_t end = file.find_first_of("\\/"); end != std::string::npos) {
        const std::string other = file.substr(0, end);
        if (!blurfiles::isThere())
            why = "for files of other add-ons you need the plugin BlurAddOns, 0.17 or newer";
        else if (blurfiles::list("addons/" + other).empty())
            why = std::format("no add-on is called {}, and {}{} has {}{}", other, addOn.empty() ? "" : "neither the add-on " + addOn + " nor ", folder.string(),
                              addOn.empty() ? "no such file" : "such a file", blurfiles::list("").empty() ? " (in an online session add-ons share nothing)" : "");
        else
            why = std::format("the add-on {} has no {} in its folder {}", other, file.substr(end + 1), kind);
    } else if (addOn.empty())
        why = std::format("it isn't in {}", folder.string());
    else
        why = std::format("it is neither in the folder {} of the add-on {} nor in {}", kind, addOn, folder.string());

    // Perhaps another add-on has one of this name.
    std::string others;
    int count = 0;
    for (const std::string& place : blurfiles::list(std::string(kind)))
        if (lowered(lastPart(place)) == lowered(lastPart(file)) && ++count <= 3) {
            std::string shown = place.substr(kind.size() + 1);
            std::ranges::replace(shown, kInto, '/');
            others += (others.empty() ? "" : " and ") + shown;
        }
    return std::format("{}: {}{}", what, why, others.empty() ? "" : ". There is " + others);
}

} // namespace triggers::shared
