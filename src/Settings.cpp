#include "Settings.hpp"

#include "AddOn.hpp"
#include "Keys.hpp"
#include "Log.hpp"
#include "Shared.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <iterator>
#include <utility>

namespace triggers {
namespace {

std::string_view trimmed(std::string_view text)
{
    constexpr std::string_view kBlank = " \t\r\n";
    const std::size_t first = text.find_first_not_of(kBlank);
    return first == std::string_view::npos ? std::string_view() : text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

std::string lowered(std::string_view text)
{
    std::string result(text);
    std::ranges::transform(result, result.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

/// Takes everything up to `separator` off the front.
std::string_view takeUntil(std::string_view& text, char separator)
{
    const std::size_t end = std::min(text.find(separator), text.size());
    const std::string_view taken = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    return trimmed(taken);
}

std::optional<float> numberFrom(std::string_view text)
{
    text = trimmed(text);
    float value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size() && std::isfinite(value) ? std::optional(value) : std::nullopt;
}

/// "0.1 -0.3 0"
std::optional<Vec3> placeFrom(std::string_view text)
{
    float values[3]{};
    text = trimmed(text);
    for (float& value : values) {
        const std::optional<float> number = numberFrom(takeUntil(text, ' '));
        if (!number)
            return std::nullopt;
        value = *number;
        text = trimmed(text);
    }
    return text.empty() ? std::optional(Vec3{values[0], values[1], values[2]}) : std::nullopt;
}

/// "28A8FF", also with a # in front of it.
std::optional<std::uint32_t> colourFrom(std::string_view text)
{
    text = trimmed(text);
    if (text.starts_with('#'))
        text.remove_prefix(1);
    std::uint32_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, 16);
    return error == std::errc() && end == text.data() + text.size() && text.size() == 6 ? std::optional(value) : std::nullopt;
}

struct Section {
    std::string name;
    std::vector<std::pair<std::string, std::string>> lines; ///< key in small letters, value

    const std::string* find(std::string_view key) const
    {
        const auto found = std::ranges::find(lines, key, &std::pair<std::string, std::string>::first);
        return found != lines.end() && !found->second.empty() ? &found->second : nullptr;
    }
};

std::vector<Section> sectionsOf(std::string_view text)
{
    if (text.starts_with("\xEF\xBB\xBF")) // some editors begin a file with that
        text.remove_prefix(3);
    std::vector<Section> sections;
    while (!text.empty()) {
        std::string_view line = takeUntil(text, '\n');
        if (line.empty() || line.front() == ';' || line.front() == '#')
            continue;
        if (line.front() == '[') {
            line.remove_prefix(1);
            sections.push_back({std::string(takeUntil(line, ']')), {}});
        }
        else if (!sections.empty() && line.find('=') != std::string_view::npos) {
            const std::string_view key = takeUntil(line, '=');
            sections.back().lines.emplace_back(lowered(key), std::string(trimmed(line)));
        }
    }
    return sections;
}

void add(std::vector<Section>& sections, std::vector<Section> more)
{
    for (Section& section : more) {
        const auto same = std::ranges::find_if(sections, [&](const Section& known) { return lowered(known.name) == lowered(section.name); });
        if (same == sections.end())
            sections.push_back(std::move(section));
        else // the first line with a key counts
            same->lines.insert(same->lines.begin(), section.lines.begin(), section.lines.end());
    }
}

/// Nothing when it isn't there.
std::optional<std::string> contentOf(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    return stream ? std::optional(std::string(std::istreambuf_iterator<char>(stream), {})) : std::nullopt;
}

/// When a file was written; the same for all that aren't there.
std::filesystem::file_time_type timeOf(const std::filesystem::path& file)
{
    std::error_code missing;
    const std::filesystem::file_time_type time = std::filesystem::last_write_time(file, missing);
    return missing ? std::filesystem::file_time_type{} : time;
}

/// What an add-on says about its car. Nothing when it says nothing.
std::string settingsIn(const OfAddOn& addOn) { return addOn ? addOn("BlurTriggers.ini").value_or("") : ""; }

/// Reads the lines of one section, and says what is wrong with them.
class Reader {
public:
    Reader(const Section& section, const std::function<void(const std::string&)>& complain) : m_section(section), m_complain(complain) {}

    const std::string* find(std::string_view key)
    {
        m_known.emplace_back(key);
        return m_section.find(key);
    }

    template <class Value>
    void read(std::string_view key, std::optional<Value>& value, std::optional<Value> (*convert)(std::string_view))
    {
        const std::string* text = find(key);
        if (text == nullptr)
            return;
        if (std::optional<Value> converted = convert(*text))
            value = std::move(converted);
        else
            m_complain(std::format("[{}] {}={} makes no sense", m_section.name, key, *text));
    }

    template <class Value>
    void read(std::string_view key, Value& value, std::optional<Value> (*convert)(std::string_view))
    {
        std::optional<Value> found;
        read(key, found, convert);
        value = std::move(found).value_or(std::move(value));
    }

    void read(std::string_view key, float& value, float least, float most)
    {
        read(key, value, &numberFrom);
        value = std::clamp(value, least, most);
    }

    void read(std::string_view key, bool& value)
    {
        float number = value ? 1.0f : 0.0f;
        read(key, number, 0, 1);
        value = number >= 0.5f;
    }

    /// To be called when everything has been read.
    void complainAboutTheRest() const
    {
        for (const auto& [key, value] : m_section.lines)
            if (std::ranges::find(m_known, key) == m_known.end())
                m_complain(std::format("[{}] {} is nothing the plugin knows", m_section.name, key));
    }

private:
    const Section& m_section;
    const std::function<void(const std::string&)>& m_complain;
    std::vector<std::string> m_known;
};

std::optional<PartName> partFrom(std::string_view text) { return partCalled(text); }

std::optional<Trigger::View> viewFrom(std::string_view text)
{
    const std::string name = lowered(text);
    return name == "inside" ? std::optional(Trigger::View::Inside) : name == "outside" ? std::optional(Trigger::View::Outside) : std::nullopt;
}

std::optional<int> keyFrom(std::string_view text)
{
    const int code = keyCode(text);
    return code != 0 ? std::optional(code) : std::nullopt;
}

/// "left, wheel"
std::optional<std::vector<Event>> buttonsFrom(std::string_view text)
{
    constexpr std::pair<std::string_view, Event> kNames[] = {{"left", Event::Left}, {"right", Event::Right}, {"middle", Event::Middle}, {"wheel", Event::Wheel}};
    std::vector<Event> buttons;
    while (!text.empty()) {
        const auto* found = std::ranges::find(kNames, lowered(takeUntil(text, ',')), &std::pair<std::string_view, Event>::first);
        if (found == std::end(kNames))
            return std::nullopt;
        buttons.push_back(found->second);
    }
    return buttons;
}

/// What is wrong with the function of a command. Whether a script really has it shows when it is used.
std::string wrongWith(const Trigger& trigger, const Command& command)
{
    if (command.function.empty())
        return "it does nothing, because it names no function (Function=)";
    if (!command.script.empty())
        return "";
    if (!command.opensPart())
        return std::format("the plugin has no function {}, only \"open\". For one of a script it needs the line Script=, too", command.function);
    const bool isPart = trigger.part && !isInTheCabin(*trigger.part);
    return isPart || !trigger.clip.empty() ? "" : "Function=open needs a part that can be opened (Part=), or a clip (Clip=)";
}

std::string wrongWith(const Trigger& trigger)
{
    std::string wrong = wrongWith(trigger, trigger);
    for (const Command& command : trigger.more)
        wrong = wrong.empty() ? wrongWith(trigger, command) : wrong;
    return wrong;
}

/// "Open | Close": what it says while the part is shut, and while it is open.
void readText(std::string_view words, Command& command)
{
    command.textShut = takeUntil(words, '|');
    command.textOpen = words.empty() ? command.textShut : std::string(trimmed(words));
}

/// What happens, and what makes it happen. `number` stands behind each key: "", "2" or "3". What isn't there stays as it is.
void readCommand(Reader& reader, const std::string& number, Command& command)
{
    if (const std::string* script = reader.find("script" + number))
        command.script = *script;
    if (const std::string* function = reader.find("function" + number))
        command.function = function->ends_with("()") ? function->substr(0, function->size() - 2) : *function;
    reader.read("button" + number, command.buttons, &buttonsFrom);
    reader.read("key" + number, command.key, &keyFrom);
}

Trigger triggerFrom(Reader& reader, std::string_view name)
{
    Trigger trigger;
    trigger.name = name;
    reader.read("part", trigger.part, &partFrom);
    const std::string* text = reader.find("text");
    readText(text != nullptr ? std::string_view(*text) : name, trigger);
    if (const std::string* clip = reader.find("clip"))
        trigger.clip = lowered(*clip);
    readCommand(reader, "", trigger);
    if (trigger.buttons.empty()) {
        trigger.buttons = {Event::Left};
        if (trigger.opensPart()) // the wheel does it bit by bit
            trigger.buttons.push_back(Event::Wheel);
    }
    for (const std::string number : {"2", "3"}) // Text2=, Button2=: something else that can be done here
        if (const std::string* another = reader.find("text" + number)) {
            Command command{.script = trigger.script, .function = trigger.function};
            readText(*another, command);
            readCommand(reader, number, command);
            if (!command.buttons.empty() || command.key != 0)
                trigger.more.push_back(std::move(command));
        }

    reader.read("point", trigger.point, &placeFrom);
    reader.read("pointinside", trigger.pointInside, &placeFrom);
    reader.read("hinge", trigger.hinge, &placeFrom);
    reader.read("axis", trigger.axis, &placeFrom);

    reader.read("colour", trigger.colour, &colourFrom);
    reader.read("size", trigger.size, 0.1f, 4);
    if (!trigger.part || isInTheCabin(*trigger.part)) { // a switch, a knob
        trigger.reach = 0.06f;
        trigger.distance = 1.5f;
    }
    else if (trigger.part->kind == kMirror || trigger.part->kind == kWindow) { // small, and close to the door
        trigger.reach = 0.18f;
        trigger.distance = 5;
    }
    reader.read("reach", trigger.reach, 0.005f, 5);
    reader.read("distance", trigger.distance, 0.1f, 100);
    reader.read("view", trigger.view, &viewFrom);
    if (const std::string* cars = reader.find("cars")) {
        for (std::string_view rest = *cars; !rest.empty();)
            if (const std::string_view car = takeUntil(rest, ','); !car.empty())
                trigger.cars.push_back(lowered(car));
    }
    return trigger;
}

} // namespace

std::optional<Action> actionFrom(std::string_view text)
{
    text = trimmed(text);
    const std::string word = lowered(takeUntil(text, ' '));
    if (word == "open" || word == "loosen") {
        const std::optional<float> degrees = numberFrom(text);
        return degrees && std::abs(*degrees) <= 360 ? std::optional(Action{word == "open" ? Action::Kind::Open : Action::Kind::Loosen, *degrees, {}}) : std::nullopt;
    }
    const std::optional<Vec3> way = word == "slide" ? placeFrom(text) : std::nullopt;
    return way && length(*way) <= 10 ? std::optional(Action{Action::Kind::Slide, 0, *way}) : std::nullopt;
}

Settings settingsFrom(const std::vector<std::string>& texts, const std::function<void(const std::string&)>& complain)
{
    std::vector<Section> sections;
    for (const std::string& text : texts)
        add(sections, sectionsOf(text));
    Settings settings;
    for (const Section& section : sections) {
        Reader reader(section, complain);
        std::string_view rest = section.name;
        const std::string kind = lowered(takeUntil(rest, ' '));
        if (kind == "pointer") {
            reader.read("hideafter", settings.pointer.hideAfter, 0, 600);
            reader.read("speed", settings.pointer.speed, 0.05f, 20);
            reader.read("size", settings.pointer.size, 0.3f, 4);
            reader.read("middle", settings.pointer.middle);
        }
        else if (kind == "general") {
            reader.read("dots", settings.dots);
            reader.read("volume", settings.volume, 0, 1);
            reader.read("stayawake", settings.staysAwake, 0, 3600);
            reader.read("together", settings.together);
            reader.read("steeringwheel", settings.steeringWheel);
            reader.read("trace", settings.trace);
        }
        else if (kind == "trigger") {
            settings.triggers.push_back(triggerFrom(reader, trimmed(rest)));
            if (const std::string wrong = wrongWith(settings.triggers.back()); !wrong.empty())
                complain(std::format("[{}] {}", section.name, wrong));
        }
        else {
            complain(std::format("[{}] is nothing the plugin knows", section.name));
            continue;
        }
        reader.complainAboutTheRest();
    }
    return settings;
}

Files::Files(const std::filesystem::path& pluginFile, BuiltIn builtIn)
    : m_settings(std::filesystem::path(pluginFile).replace_extension(L".ini")), m_folder(std::filesystem::path(pluginFile).replace_extension()), m_builtIn(std::move(builtIn))
{
}

void Files::createSettings(std::string_view text) const
{
    std::error_code ignored;
    if (text.empty() || std::filesystem::exists(m_settings, ignored))
        return;
    if (!std::ofstream(m_settings, std::ios::binary).write(text.data(), static_cast<std::streamsize>(text.size())))
        warning("{} can't be written", m_settings.string());
}

Settings Files::load(const std::vector<std::string>& names, OfAddOn ofAddOn, FolderOfAddOn folderOfAddOn, std::string addOn)
{
    const auto isPlain = [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-' || c == ' ' || c == '.'; };
    m_ofAddOn = std::move(ofAddOn);
    m_folderOfAddOn = std::move(folderOfAddOn);
    m_addOn = std::move(addOn);
    m_ofCar.clear();
    for (const std::string& name : names)
        if (!name.empty() && std::ranges::all_of(name, isPlain) && name.front() != '.')
            m_ofCar.push_back(m_folder / (name + ".ini"));

    m_written = {timeOf(m_settings)};
    std::vector<std::string> texts{contentOf(m_settings).value_or("")};
    texts.push_back(m_fromAddOn = settingsIn(m_ofAddOn));
    for (const std::filesystem::path& file : m_ofCar) {
        m_written.push_back(timeOf(file));
        texts.push_back(contentOf(file).value_or(""));
    }
    return settingsFrom(texts, [](const std::string& complaint) { warning("settings: {}", complaint); });
}

bool Files::hasChanged() const
{
    std::vector<std::filesystem::file_time_type> now{timeOf(m_settings)};
    for (const std::filesystem::path& file : m_ofCar)
        now.push_back(timeOf(file));
    if (now != m_written)
        return true;
    const std::string fromAddOn = settingsIn(m_ofAddOn); // an editor that writes it empties it first
    return !fromAddOn.empty() && fromAddOn != m_fromAddOn;
}

std::optional<std::string> Files::sound(const std::string& name) const
{
    const std::string file = shared::withEnding(shared::kSounds, name);
    if (!shared::isPlain(file)) // it is in a folder further down, or in another add-on
        return shared::contentOf(shared::kSounds, file, m_addOn);
    for (const char* folder : {"audio\\", "trigger sounds\\"}) // until 0.3 they had a folder of their own
        if (std::optional<std::string> content = m_ofAddOn ? m_ofAddOn(folder + file) : std::nullopt)
            return content;
    if (std::optional<std::string> content = shared::contentOf(shared::kSounds, file, m_addOn))
        return content;
    if (std::optional<std::string> content = contentOf(m_folder / std::u8string(file.begin(), file.end())))
        return content;
    const auto found = m_builtIn.find(lowered(file));
    return found != m_builtIn.end() ? std::optional(std::string(found->second)) : std::nullopt;
}

std::optional<std::string> Files::clip(const std::string& key) const { return shared::contentOf(shared::kClips, key, m_addOn); }

std::map<std::string, std::string> Files::clips() const
{
    std::map<std::string, std::string> found;
    if (m_ofAddOn && m_folderOfAddOn)
        for (const std::string& name : m_folderOfAddOn("animations"))
            if (const std::string small = lowered(name); small.ends_with(".cycle"))
                found.emplace(small, m_ofAddOn("animations\\" + name).value_or(""));
    std::error_code ignored;
    for (const auto& entry : std::filesystem::directory_iterator(m_folder, ignored))
        if (const std::string small = lowered(entry.path().filename().string()); small.ends_with(".cycle"))
            found.emplace(small, contentOf(entry.path()).value_or(""));
    return found;
}

} // namespace triggers
