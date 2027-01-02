#include "Settings.hpp"

#include "AddOn.hpp"
#include "Keys.hpp"
#include "Log.hpp"
#include "Shared.hpp"
#include "Text.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <iterator>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace triggers {
namespace {

using settings::Group;
using settings::Node;

constexpr const char* kFile = "BlurTriggers.json";

Vec3 placeFrom(const std::array<float, 3>& numbers) { return {numbers[0], numbers[1], numbers[2]}; }

Trigger::View viewIn(const Node& node)
{
    const std::string name = settings::lettersOf(settings::textIn(node));
    if (name != "inside" && name != "outside")
        throw std::runtime_error("it should be \"inside\" or \"outside\"");
    return name == "inside" ? Trigger::View::Inside : Trigger::View::Outside;
}

/// ["left", "wheel"]
std::vector<Event> buttonsIn(const Node& node)
{
    constexpr std::pair<std::string_view, Event> kNames[] = {{"left", Event::Left}, {"right", Event::Right}, {"middle", Event::Middle}, {"wheel", Event::Wheel}};
    std::vector<Event> buttons;
    for (const std::string& name : settings::textsIn(node)) {
        const auto* const found = std::ranges::find(kNames, settings::lettersOf(name), &std::pair<std::string_view, Event>::first);
        if (found == std::end(kNames))
            throw std::runtime_error(std::format("there is no button \"{}\", only left, right, middle and wheel", name));
        buttons.push_back(found->second);
    }
    return buttons;
}

/// "Open | Close": what it says while the part is shut, and while it is open.
void readText(std::string_view words, Command& command)
{
    command.textShut = settings::takeUntil(words, '|');
    command.textOpen = words.empty() ? command.textShut : std::string(settings::trimmed(words));
}

/// What happens, and what makes it happen. What isn't there stays as it is.
void readCommand(Group& group, Command& command)
{
    group.with("text", [&](const Node& node) { readText(settings::textIn(node), command); });
    group.with("button", [&](const Node& node) { command.buttons = buttonsIn(node); });
    group.with("key", [&](const Node& node) {
        const std::string name = settings::textIn(node);
        command.key = keyCode(name);
        if (command.key == 0)
            throw std::runtime_error(std::format("there is no key \"{}\"", name));
    });
    group.read("script", command.script);
    for (const auto& [name, function] : {std::pair{"function", &command.function}, std::pair{"release", &command.release}}) {
        group.read(name, *function);
        if (function->ends_with("()"))
            function->resize(function->size() - 2);
    }
}

/// What a trigger says. `name` is also what its bubble shows when nothing else is said.
Trigger triggerIn(Group& group, const std::string& name)
{
    Trigger trigger;
    trigger.name = name;
    group.with("part", [&](const Node& node) {
        const std::string part = settings::textIn(node);
        trigger.part = partCalled(part);
        if (!trigger.part)
            throw std::runtime_error(std::format("no part of a car is called \"{}\"", part));
    });
    group.with("clip", [&](const Node& node) { trigger.clip = lowered(settings::textIn(node)); });
    readText(name, trigger);
    readCommand(group, trigger);
    if (trigger.buttons.empty()) {
        trigger.buttons = {Event::Left};
        if (trigger.opensPart()) // the wheel does it bit by bit
            trigger.buttons.push_back(Event::Wheel);
    }
    Group more = group.group("more");
    for (auto& [what, one] : more.groups()) {
        Command command{.script = trigger.script, .function = trigger.function};
        readText(what, command);
        readCommand(one, command);
        one.finish();
        if (command.buttons.empty() && command.key == 0)
            one.complain("it needs a \"button\" or a \"key\"");
        else
            trigger.more.push_back(std::move(command));
    }

    constexpr float kFarthest = 100; // metres from the middle of the car
    if (const Node* const point = group.find("point"); point != nullptr && !point->isTable()) {
        group.readNumbers<3>("point", trigger.point, -kFarthest, kFarthest, &placeFrom);
    } else {
        Group places = group.group("point");
        places.readNumbers<3>("outside", trigger.point, -kFarthest, kFarthest, &placeFrom);
        places.readNumbers<3>("inside", trigger.pointInside, -kFarthest, kFarthest, &placeFrom);
        places.finish();
    }
    Group hinge = group.group("hinge");
    hinge.readNumbers<3>("point", trigger.hinge, -kFarthest, kFarthest, &placeFrom);
    hinge.readNumbers<3>("axis", trigger.axis, -kFarthest, kFarthest, &placeFrom);
    hinge.finish();

    Group bubble = group.group("bubble");
    bubble.with("colour", [&](const Node& node) { trigger.colour = settings::colourFrom(settings::textIn(node)); });
    bubble.read("size", trigger.size, 0.1f, 4);
    bubble.finish();
    if (!trigger.part || isInTheCabin(*trigger.part)) { // a switch, a knob
        trigger.reach = 0.06f;
        trigger.distance = 1.5f;
    }
    else if (trigger.part->kind == kMirror || trigger.part->kind == kWindow) { // small, and close to the door
        trigger.reach = 0.18f;
        trigger.distance = 5;
    }
    group.read("reach", trigger.reach, 0.005f, 5);
    group.read("distance", trigger.distance, 0.1f, 100);
    group.with("view", [&](const Node& node) { trigger.view = viewIn(node); });
    group.read("cars", trigger.cars);
    for (std::string& car : trigger.cars)
        car = lowered(std::move(car));
    return trigger;
}

/// What is wrong with the function of a command. Whether a script really has it shows when it is used.
std::string wrongWith(const Trigger& trigger, const Command& command)
{
    if (!command.release.empty() && command.script.empty())
        return "\"release\" names a function of a script, so it needs \"script\", too";
    if (!command.release.empty() && command.key == 0 && !command.listensTo(Event::Left) && !command.listensTo(Event::Middle))
        return "\"release\" needs something that one can hold: the button left or middle, or a \"key\"";
    if (command.function.empty())
        return "it does nothing, because it names no \"function\"";
    if (!command.script.empty())
        return "";
    if (!command.opensPart())
        return std::format("the plugin has no function {}, only \"open\". For one of a script it needs \"script\", too", command.function);
    const bool isPart = trigger.part && !isInTheCabin(*trigger.part);
    return isPart || !trigger.clip.empty() ? "" : "the function \"open\" needs a \"part\" that can be opened, or a \"clip\"";
}

std::string wrongWith(const Trigger& trigger)
{
    std::string wrong = wrongWith(trigger, trigger);
    for (const Command& command : trigger.more)
        wrong = wrong.empty() ? wrongWith(trigger, command) : wrong;
    return wrong;
}

/// All triggers of a file. One that names a group has everything that stands there, too, and what it says itself comes first.
std::vector<Node> triggersOf(Group& file, const settings::Complain& tell)
{
    constexpr const char* kGroup = "group";
    const Node* const groups = file.find("groups");
    const Node* const listed = file.find("triggers");
    std::vector<Node> all;
    for (const Node& one : listed != nullptr ? listed->items : std::vector<Node>()) {
        if (one.find(kGroup) == nullptr) {
            all.push_back(one);
            continue;
        }
        Node own = one;
        Group(&one, "triggers." + one.name, tell).with(kGroup, [&](const Node& node) {
            const std::string name = settings::textIn(node);
            const Node* const group = groups != nullptr ? groups->find(name) : nullptr;
            if (group == nullptr)
                throw std::runtime_error(std::format("there is no group \"{}\" in \"groups\"", name));
            own = settings::merged(*group, one);
        });
        std::erase_if(own.items, [&](const Node& item) { return settings::lettersOf(item.name) == kGroup; });
        all.push_back(std::move(own));
    }
    return all;
}

void readGeneral(Group& file, Settings& all)
{
    Group pointer = file.group("pointer");
    pointer.read("hide_after", all.pointer.hideAfter, 0, 600);
    pointer.read("speed", all.pointer.speed, 0.05f, 20);
    pointer.read("size", all.pointer.size, 0.3f, 4);
    pointer.read("middle", all.pointer.middle);
    pointer.read("dots", all.dots);
    pointer.finish();
    Group sounds = file.group("sounds");
    sounds.read("volume", all.volume, 0, 1);
    sounds.finish();
    Group cars = file.group("cars");
    cars.read("stay_awake", all.staysAwake, 0, 3600);
    cars.read("steering_wheel", all.steeringWheel);
    cars.finish();
    Group lan = file.group("lan");
    lan.read("together", all.together);
    lan.finish();
    file.read("trace", all.trace);
}

/// When a file was written; the same for all that aren't there.
std::filesystem::file_time_type timeOf(const std::filesystem::path& file)
{
    std::error_code missing;
    const std::filesystem::file_time_type time = std::filesystem::last_write_time(file, missing);
    return missing ? std::filesystem::file_time_type{} : time;
}

} // namespace

std::optional<Action> actionFrom(std::string_view text)
{
    text = settings::trimmed(text);
    const std::string word = settings::lettersOf(settings::takeUntil(text, ' '));
    if (word == "open" || word == "loosen") {
        const std::optional<double> degrees = settings::numberFrom(text);
        return degrees && std::abs(*degrees) <= 360 ? std::optional(Action{word == "open" ? Action::Kind::Open : Action::Kind::Loosen, static_cast<float>(*degrees), {}}) : std::nullopt;
    }
    if (word != "slide")
        return std::nullopt;
    std::array<float, 3> way{};
    for (float& number : way) {
        text = settings::trimmed(text);
        const std::optional<double> one = settings::numberFrom(settings::takeUntil(text, ' '));
        if (!one)
            return std::nullopt;
        number = static_cast<float>(*one);
    }
    const Vec3 slide = placeFrom(way);
    return text.empty() && length(slide) <= 10 ? std::optional(Action{Action::Kind::Slide, 0, slide}) : std::nullopt;
}

Settings settingsFrom(const std::vector<SettingsText>& texts, const settings::Complain& complain)
{
    Settings all;
    std::vector<Node> triggers;
    for (const SettingsText& text : texts) {
        const settings::Complain tell = [&](const std::string& problem) { complain(std::format("{}, {}", text.file, problem)); };
        const std::optional<Node> tree = settings::read(text.json, tell);
        if (!tree)
            continue;
        Group file(&*tree, "", tell);
        readGeneral(file, all);
        const std::vector<Node> own = triggersOf(file, tell);
        file.finish();
        const std::size_t before = triggers.size();
        for (const Node& one : own) {
            Group alone(&one, "triggers." + one.name, tell); // only to hear what is wrong in this file
            if (!alone.isThere())
                continue;
            triggerIn(alone, one.name);
            alone.finish();
            const auto same = std::ranges::find_if(triggers, [&](const Node& known) { return settings::lettersOf(known.name) == settings::lettersOf(one.name); });
            if (same == triggers.end()) {
                triggers.push_back(one);
                continue;
            }
            if (static_cast<std::size_t>(same - triggers.begin()) >= before)
                alone.complain("another trigger in this file has the same name");
            *same = settings::merged(std::move(*same), one);
        }
    }
    const settings::Complain silent = [](const std::string&) {};
    for (const Node& one : triggers) {
        Group group(&one, "", silent);
        all.triggers.push_back(triggerIn(group, one.name));
        if (const std::string wrong = wrongWith(all.triggers.back()); !wrong.empty())
            complain(std::format("the trigger \"{}\": {}", one.name, wrong));
    }
    return all;
}

Files::Files(const std::filesystem::path& pluginFile, BuiltIn builtIn)
    : m_settings(std::filesystem::path(pluginFile).replace_extension(L".json")), m_folder(std::filesystem::path(pluginFile).replace_extension()), m_builtIn(std::move(builtIn))
{
}

void Files::createSettings(std::string_view first) const
{
    const settings::Complain complain = [](const std::string& problem) { warning("{}: {}", kFile, problem); };
    if (!first.empty() && !settings::create(m_settings, first, complain))
        warning("{} can't be written", m_settings.string());
}

Files::Times Files::times() const
{
    Times all{timeOf(m_settings)};
    for (const std::filesystem::path& file : m_ofCar)
        all.push_back(timeOf(file));
    return all;
}

SettingsText Files::ofAddOn() const
{
    return {.file = std::format("{} of the add-on {}", kFile, m_addOn), .json = m_ofAddOn ? m_ofAddOn(kFile) : std::nullopt};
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
            m_ofCar.push_back(m_folder / (name + ".json"));

    m_written = times();
    m_fromAddOn = this->ofAddOn();
    const auto textOf = [](const std::filesystem::path& file) { return SettingsText{file.filename().string(), settings::contentOf(file)}; };
    std::vector<SettingsText> texts{textOf(m_settings), m_fromAddOn};
    for (const std::filesystem::path& file : m_ofCar)
        texts.push_back(textOf(file));
    return settingsFrom(texts, [](const std::string& complaint) { warning("{}", complaint); });
}

bool Files::hasChanged() const
{
    if (times() != m_written)
        return true;
    const std::optional<std::string> now = ofAddOn().json;
    return now && !now->empty() && now != m_fromAddOn.json; // (an editor that writes it empties it first)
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
    if (std::optional<std::string> content = settings::contentOf(m_folder / std::u8string(file.begin(), file.end())))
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
            found.emplace(small, settings::contentOf(entry.path()).value_or(""));
    return found;
}

} // namespace triggers
