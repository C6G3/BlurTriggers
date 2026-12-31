#pragma once
// BlurTriggers.ini: the triggers, and how pointer and bubbles look.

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

/// Reads the texts of the ini for all cars and of those for a single one: there a section of the same name changes only the
/// lines it has, and other sections come in addition. `complain` hears about every line that makes no sense; it then counts
/// as if it wasn't there.
Settings settingsFrom(const std::vector<std::string>& texts, const std::function<void(const std::string&)>& complain);

/// "open 65", "slide 0 -0.3 0" or "loosen 65". Nothing when it is none of these.
std::optional<Action> actionFrom(std::string_view text);

/// Gives the content of a file that an add-on car brings along, or nothing; and the names of all files in one of its folders.
using OfAddOn = std::function<std::optional<std::string>(const std::string& file)>;
using FolderOfAddOn = std::function<std::vector<std::string>(const std::string& folder)>;

/// The sounds inside the plugin, by their names: "door open.wav".
using BuiltIn = std::map<std::string, std::string_view>;

/// The files with settings, sounds and clips. Next to the plugin is BlurTriggers.ini, for all cars. An add-on car can bring a
/// BlurTriggers.ini of its own, a folder "audio" with sounds and a folder "animations" with clips. The player can make a folder BlurTriggers
/// next to the plugin, with settings for a single car, such as chiron.ini, sounds that take the place of those in the plugin, and clips. And there are
/// the clips and sounds of all other add-ons, by names like "chiron/roof.cycle", see Shared.hpp. The ending can always be left out.
class Files {
public:
    Files(const std::filesystem::path& pluginFile, BuiltIn builtIn);

    /// Writes BlurTriggers.ini when there is none yet. It is inside the plugin and not beside it in its zip, because then an
    /// update would take everybody's own triggers away.
    void createSettings(std::string_view text) const;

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
    std::filesystem::path m_settings, m_folder;
    BuiltIn m_builtIn;
    std::vector<std::filesystem::path> m_ofCar; ///< also those that aren't there: they may come
    std::vector<std::filesystem::file_time_type> m_written;
    std::string m_fromAddOn; ///< what its settings said
    OfAddOn m_ofAddOn;
    FolderOfAddOn m_folderOfAddOn;
    std::string m_addOn; ///< what the add-on of the car is called in the tree
};

} // namespace triggers
