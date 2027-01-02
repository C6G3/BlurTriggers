#pragma once
// BlurTriggers.json: the triggers, and how pointer and bubbles look. docs/MODDING.md explains every name in it:
//
//   {
//       "pointer": { "hide_after": 3, "speed": 1, "size": 1, "middle": false, "dots": true },
//       "sounds": { "volume": 0.8 },
//       "cars": { "stay_awake": 60, "steering_wheel": true },
//       "lan": { "together": true },
//       "groups": {                                     what several triggers have in common
//           "Steering wheel": { "part": "SteeringWheel", "view": "inside", "script": "dash.lua", "bubble": { "colour": "28A8FF", "size": 0.4 } }
//       },
//       "triggers": {
//           "Left door": { "part": "Door Left", "point": { "outside": [-0.95, 0.32, -0.17], "inside": [-0.74, 0.45, 0.45] }, "function": "open" },
//           "Mute": { "group": "Steering wheel", "point": [-0.49, 0.42, 0.55], "button": "left", "function": "mute" }
//       }
//   }

#include "SettingsTree.hpp"
#include "Triggers.hpp"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace triggers {

struct Settings {
    Pointer::Settings pointer;
    bool dots = true;   ///< what could be clicked shows a small dot, as long as the pointer is there
    float volume = 0.8f;
    float staysAwake = 60; ///< seconds: so long one can still use the triggers of a car one has left, when it isn't one's own
    bool together = true;  ///< in a race with others in one network they see and hear what this player opens, and he what they do
    bool steeringWheel = true; ///< it turns with the driver's hands, in every car
    bool trace = false; ///< writes the parts of a car to the log, and now and then where everything is
    std::vector<Trigger> triggers;
};

/// What is in one of those files.
struct SettingsText {
    std::string file; ///< as a message calls it
    std::optional<std::string> json;
};

/// Reads the file for all cars and those for a single one: there a trigger with the same name changes only what it has itself, and others come in
/// addition. `complain` hears about everything that makes no sense; it then counts as if it wasn't there.
Settings settingsFrom(const std::vector<SettingsText>& texts, const settings::Complain& complain);

/// "open 65", "slide 0 -0.3 0" or "loosen 65". Nothing when it is none of these.
std::optional<Action> actionFrom(std::string_view text);

/// Gives the content of a file that an add-on car brings along, or nothing; and the names of all files in one of its folders.
using OfAddOn = std::function<std::optional<std::string>(const std::string& file)>;
using FolderOfAddOn = std::function<std::vector<std::string>(const std::string& folder)>;

/// The sounds inside the plugin, by their names: "door open.wav".
using BuiltIn = std::map<std::string, std::string_view>;

/// The files with settings, sounds and clips. Next to the plugin is BlurTriggers.json, for all cars. An add-on car can bring a
/// BlurTriggers.json of its own, a folder "audio" with sounds and a folder "animations" with clips. The player can make a folder BlurTriggers
/// next to the plugin, with settings for a single car, such as roadster.json, sounds that take the place of those in the plugin, and clips. And there
/// are the clips and sounds of all other add-ons, by names like "roadster/roof.cycle", see Shared.hpp. The ending can always be left out.
class Files {
public:
    Files(const std::filesystem::path& pluginFile, BuiltIn builtIn);

    /// Writes BlurTriggers.json when there is none yet, with this text: settings::create().
    void createSettings(std::string_view first) const;

    /// Reads the settings for a car: its names in the game, such as "bmw_m3e92_drift", the most exact one last, and what it
    /// brings along; `addOn` is the name of its add-on in the tree. Without a name: only what counts for all.
    Settings load(const std::vector<std::string>& names, OfAddOn ofAddOn, FolderOfAddOn folderOfAddOn = {}, std::string addOn = {});
    /// Has anybody written to the settings since then, next to the plugin or in the add-on of the car?
    bool hasChanged() const;
    /// The content of a .wav file, for the car that was loaded. Nothing when there is none of this name.
    std::optional<std::string> sound(const std::string& name) const;
    /// The clips there are for that car: name, in small letters, and content.
    std::map<std::string, std::string> clips() const;
    /// One more, by what shared::keyOf() calls it.
    std::optional<std::string> clip(const std::string& key) const;

    const std::string& addOn() const { return m_addOn; }
    /// The player's own.
    const std::filesystem::path& folder() const { return m_folder; }

private:
    using Times = std::vector<std::filesystem::file_time_type>;
    Times times() const;
    SettingsText ofAddOn() const;

    std::filesystem::path m_settings, m_folder;
    BuiltIn m_builtIn;
    std::vector<std::filesystem::path> m_ofCar; ///< also those that aren't there: they may come
    Times m_written;
    SettingsText m_fromAddOn; ///< what its settings said
    OfAddOn m_ofAddOn;
    FolderOfAddOn m_folderOfAddOn;
    std::string m_addOn; ///< what the add-on of the car is called in the tree
};

} // namespace triggers
