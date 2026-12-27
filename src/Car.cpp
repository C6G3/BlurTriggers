#include "Car.hpp"

#include "AddOn.hpp"
#include "Log.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <string_view>
#include <utility>

namespace triggers {
namespace {

constexpr float kStep = 0.125f; ///< of the whole way, for one notch of the wheel

Box boxOf(const blur::Element& element)
{
    // A part's box is counted from its zero point. All panels have theirs in the middle of the car.
    return {element.seat.place + element.low, element.seat.place + element.high};
}

blur::Part* partIn(blur::DrawnCar& car, PartName name)
{
    for (const PartName& other : otherNames(name)) {
        blur::Part& part = car.parts[other.kind].places[other.place];
        if (part.element != nullptr)
            return &part;
    }
    return nullptr;
}

PartName nameOfPart(const blur::DrawnCar& car, const blur::Part& part)
{
    const auto distance = reinterpret_cast<std::uintptr_t>(&part) - reinterpret_cast<std::uintptr_t>(car.parts);
    return {static_cast<int>(distance / sizeof(blur::PartsOfKind)), static_cast<int>(distance % sizeof(blur::PartsOfKind) / sizeof(blur::Part))};
}

/// The hinge the game has for a part. When there are two, the second one is for opening it wide.
std::optional<Line> hingeOfGame(const blur::CarRecord* record, PartName name)
{
    const blur::Hinges* hinges = record != nullptr ? record->hinges.get<blur::Hinges>() : nullptr;
    std::optional<Line> found;
    for (int i = 0; hinges != nullptr && i < hinges->count; ++i) {
        const blur::Hinge* hinge = hinges->list[i];
        const auto* part = hinge != nullptr && hinge->type == blur::kSwings ? hinge->part.get<blur::PartNumbers>() : nullptr;
        if (part != nullptr && part->kind == name.kind && part->place == name.place)
            found = Line{hinge->position, hinge->axis};
    }
    return found;
}

std::string lowered(std::string_view text)
{
    std::string result(text);
    std::ranges::transform(result, result.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

Box cabinOf(blur::DrawnCar& car)
{
    const blur::Part* door = partIn(car, {kDoor, 5});
    if (door == nullptr)
        return {{-0.6f, 0.35f, -1.2f}, {0.6f, 0.95f, 0.8f}};
    const Box box = boxOf(*door->element);
    float top = box.high.y;
    for (const blur::Part& window : car.parts[kWindow].places)
        if (window.element != nullptr)
            top = std::max(top, boxOf(*window.element).high.y);
    return cabinFrom(box, top);
}

/// Where the middle of a part is now, in the world.
Vec3 middleOf(const blur::Part& part) { return part.shown.toWorld(part.element->seat.toLocal(boxOf(*part.element).middle())); }

/// The same place, seen from something that sits in the car.
Line seenFrom(const Frame& seat, const Line& line) { return {seat.toLocal(line.point), seat.axes.toLocal(line.direction)}; }

/// Its names in the game, the most exact one last: Dodge_ViperACR_Stock, and more exactly Dodge_ViperACR_Legend_III.
std::vector<std::string> namesOf(const blur::CarRecord* record)
{
    std::vector<std::string> names;
    if (record != nullptr)
        for (const char* name : {record->picture, record->name})
            if (name != nullptr && std::ranges::find(names, lowered(name)) == names.end())
                names.push_back(lowered(name));
    return names;
}

} // namespace

Car::Car(std::uint32_t handle, const blur::Vehicle& vehicle, const blur::CarRecord* record, const Files& files)
    : m_handle(handle), m_drawn(vehicle.drawn), m_number(vehicle.number), m_record(record), m_files(files), m_cabin(cabinOf(*vehicle.drawn))
{
}

void Car::readSettings(Sounds& sounds)
{
    const std::vector<std::string> names = namesOf(m_record);
    m_active.clear(); // it points into the old settings
    m_settings = m_files.load(names, [car = m_number](const std::string& file) { return fileOfAddOn(car, file); });
    if (m_settings.trace)
        info("car {} \"{}\", cabin {:.2f} {:.2f} {:.2f} to {:.2f} {:.2f} {:.2f}", m_number, names.empty() ? "" : names.back(), m_cabin.low.x,
             m_cabin.low.y, m_cabin.low.z, m_cabin.high.x, m_cabin.high.y, m_cabin.high.z);
    sounds.forget(soundOf("")); // they may have changed, too
    for (const Trigger& trigger : m_settings.triggers) {
        const auto isThis = [&](const std::string& car) { return car == std::to_string(m_number) || std::ranges::find(names, car) != names.end(); };
        if (!trigger.cars.empty() && std::ranges::none_of(trigger.cars, isThis))
            continue;
        Active active;
        active.trigger = &trigger;
        active.point = trigger.point.value_or(Vec3{});
        active.pointInside = trigger.pointInside.value_or(active.point);
        if (trigger.part) {
            blur::Part* part = partIn(*m_drawn, *trigger.part);
            if (part == nullptr)
                continue;
            Moved moved = movedPart(*part);
            moved.hinge = {trigger.hinge.value_or(moved.hinge.point), trigger.axis.value_or(moved.hinge.direction)};
            const Box box = boxOf(*part->element);
            active.on = moved;
            active.point = trigger.point.value_or(usualPoint(moved.name, box, moved.hinge));
            active.pointInside = trigger.pointInside.value_or(moved.name.kind == kDoor ? usualPoint(moved.name, box, moved.hinge, true) : active.point);
            const PartSounds usual = usualOpening(moved.name).sounds;
            for (const std::string& sound : {usual.open, usual.close, usual.move})
                prepare(sound, sounds);
        }
        if (m_settings.trace)
            info("  \"{}\" at {:.2f} {:.2f} {:.2f}, from inside at {:.2f} {:.2f} {:.2f}", trigger.name, active.point.x, active.point.y, active.point.z,
                 active.pointInside.x, active.pointInside.y, active.pointInside.z);
        m_active.push_back(std::move(active));
    }
}

/// A part, and the line it turns around.
Car::Moved Car::movedPart(blur::Part& part) const
{
    const PartName name = nameOfPart(*m_drawn, part);
    return {&part, name, usualHinge(name, boxOf(*part.element), hingeOfGame(m_record, name))};
}

std::optional<Car::Moved> Car::partOf(PartName name) const
{
    blur::Part* part = partIn(*m_drawn, name);
    if (part == nullptr)
        return std::nullopt;
    // The settings may say something else about its hinge.
    const auto same = std::ranges::find_if(m_active, [&](const Active& active) { return active.on && active.on->part == part; });
    return same != m_active.end() ? *same->on : movedPart(*part);
}

/// The game leaves out some parts, for example the side window of the player's driver: they never get a place in the world.
bool Car::isDrawn(const blur::Part& part) const
{
    constexpr float kFar = 20; // metres
    return !part.isGone && length(part.shown.place - m_drawn->frame.place) < kFar;
}

void Car::addHandles(const Picture& picture, bool isAwake, std::vector<Handle>& handles) const
{
    const Vec3 camera = m_drawn->frame.toLocal(picture.camera.place);
    const bool isInside = isInCabin(camera);
    for (const Active& active : m_active) {
        const Trigger& trigger = *active.trigger;
        const blur::Part* part = active.on ? active.on->part : nullptr;
        const bool isThere = isAwake && (part == nullptr || isDrawn(*part));
        const bool isShut = part != nullptr && positionOf(*part).amount < 0.05f; // what is open is seen from both sides
        const bool isRightSide = trigger.view == Trigger::View::Anywhere || (trigger.view == Trigger::View::Inside) == isInside;
        const bool isCovered = isShut && (isInside ? !isInReachFromInside(active.on->name) : isHidden(active.on->name, active.point, camera, m_cabin));
        Handle handle;
        handle.place = placeOf(active, isInside);
        handle.reach = trigger.reach;
        handle.isInSight = isThere && isRightSide && !isCovered && length(handle.place - picture.camera.place) < trigger.distance;
        handles.push_back(handle);
    }
}

Vec3 Car::placeOf(const Active& active, bool isInside) const
{
    const Vec3& point = isInside ? active.pointInside : active.point;
    return active.on ? active.on->part->shown.toWorld(active.on->part->element->seat.toLocal(point)) : m_drawn->frame.toWorld(point);
}

/// What the game's physics have counts as open.
Car::Position Car::positionOf(const blur::Part& part) const
{
    if (part.isLoose)
        return {1, 1};
    const auto going = m_going.find(&part);
    return going != m_going.end() ? Position{going->second.motion.amount(), going->second.motion.aim()} : Position{};
}

std::optional<Car::Done> Car::use(const Moved& moved, bool isWheel, float notches, const Frame& camera, Sounds& sounds)
{
    if (isInTheCabin(moved.name)) // a steering wheel doesn't open
        return std::nullopt;
    Opening how = usualOpening(moved.name);
    if (m_going.contains(moved.part)) // it is on some way already, perhaps on that of a script
        how.action = {};
    const float aim = positionOf(*moved.part).aim;
    if (!isWheel)
        return move(moved, how, aim > 0.5f ? 0.0f : 1.0f, camera, sounds);
    // What has come loose is fastened first.
    return move(moved, how, moved.part->isLoose ? 0 : aim + notches * kStep, camera, sounds);
}

std::optional<Car::Done> Car::move(const Moved& moved, const Opening& how, float amount, const Frame& camera, Sounds& sounds)
{
    blur::Part& part = *moved.part;
    const bool opens = amount > 0.5f;
    if (part.isGone)
        return std::nullopt;
    for (const std::string& sound : {how.sounds.open, how.sounds.close, how.sounds.move})
        prepare(sound, sounds);
    // After a crash the game's physics have it, or because a script has let it go. Shutting it fastens it.
    if (part.isLoose || how.action.kind == Action::Kind::Loosen) {
        if (opens == part.isLoose)
            return std::nullopt;
        if (opens && part.hingeCount == 0)
            warning("the game has no hinge for {} in this car, so it can't be let go", nameOf(moved.name));
        play(opens ? how.sounds.open : how.sounds.close, part, 1, camera, sounds);
        m_orders.push_back({m_drawn, &part, opens ? how.action.degrees : 0});
        return Done{moved.name, how, opens ? 1.0f : 0.0f};
    }

    auto [place, isNew] = m_going.try_emplace(&part);
    Going& going = place->second;
    if (isNew)
        going.shut = going.last = part.seat;
    if (how.action.kind != Action::Kind::None) {
        going.action = how.action;
        going.way = {moved.hinge, how.action.kind == Action::Kind::Open ? how.action.degrees : 0, how.action.slide};
    }
    going.seconds = how.seconds;
    going.sounds = how.sounds;
    if (going.way.slide != Vec3{} && how.sounds.move.empty()) // that is a motor, which one hears all the way
        going.sounds = {"", "", amount > 0 ? how.sounds.open : how.sounds.close};
    going.motion.moveTo(amount);
    return Done{moved.name, {going.action, how.seconds, how.sounds}, going.motion.aim()};
}

void Car::moveLike(const Done& done, const Frame& camera, Sounds& sounds)
{
    const std::optional<Moved> moved = partOf(done.part);
    if (!moved)
        return;
    Opening how = done.how;
    const Opening usual = usualOpening(moved->name, how.action.kind != Action::Kind::None ? std::optional(how.action) : std::nullopt);
    const auto instead = [this](std::string& sound, const std::string& ours) {
        if (!sound.empty() && !m_files.sound(sound))
            sound = ours;
    };
    instead(how.sounds.open, usual.sounds.open);
    instead(how.sounds.close, usual.sounds.close);
    instead(how.sounds.move, usual.sounds.move);
    move(*moved, how, done.amount, camera, sounds);
}

/// An add-on car can have a sound of the same name as another one.
std::string Car::soundOf(const std::string& sound) const { return std::format("{}/{}", m_number, sound); }

/// Reads it now, so that nothing has to wait when it is heard.
void Car::prepare(const std::string& sound, Sounds& sounds) const
{
    if (sound.empty() || sounds.has(soundOf(sound)))
        return;
    const std::optional<std::string> content = m_files.sound(sound);
    if (!content)
        warning("there is no sound {}", sound);
    sounds.add(soundOf(sound), content.value_or(""));
}

void Car::play(const std::string& sound, const blur::Part& part, float volume, const Frame& camera, Sounds& sounds) const
{
    if (sound.empty())
        return;
    prepare(sound, sounds);
    sounds.play(soundOf(sound), heardFrom(camera, middleOf(part), m_settings.volume * volume));
}

void Car::moveParts(float seconds, const Frame& camera, Sounds& sounds)
{
    constexpr float kAjar = 0.1f;
    for (auto entry = m_going.begin(); entry != m_going.end();) {
        blur::Part& part = *entry->first;
        Going& going = entry->second;
        const bool wasPutBack = part.seat != going.last; // by the game: a new race with the same car, or a repair
        const bool hasCrashed = part.isLoose || part.isGone;
        const bool hasMotor = !going.sounds.move.empty() || going.way.slide != Vec3{};
        const float before = going.motion.amount();
        going.motion.update(seconds, going.seconds, hasMotor ? Motion::Drive::Motor : Motion::Drive::Push);
        const float amount = going.motion.amount();
        if (!wasPutBack && !hasCrashed) {
            if (before == 0 && amount > 0 && going.motion.aim() > 0)
                play(going.sounds.open, part, 1, camera, sounds);
            if (amount == 0 && std::exchange(going.isAjar, false))
                play(going.sounds.close, part, 1, camera, sounds);
            going.isAjar = going.isAjar || amount > kAjar;
            if (!going.sounds.move.empty() && seconds > 0 && !going.motion.isAtRest())
                sounds.keepPlaying(&part, soundOf(going.sounds.move), heardFrom(camera, middleOf(part), m_settings.volume));
        }
        const bool isShut = going.motion.isAtRest() && amount == 0;
        if (wasPutBack || hasCrashed || isShut) {
            if (!wasPutBack)
                part.seat = going.shut;
            entry = m_going.erase(entry);
            continue;
        }

        // The way is known in the car, the seat in what the part hangs on.
        const Frame parent = part.parent != nullptr && part.parent->element != nullptr ? part.parent->element->seat : Frame{};
        Way way = going.way;
        if (way.hinge)
            way.hinge = seenFrom(parent, *way.hinge);
        way.slide = parent.axes.toLocal(way.slide);
        going.last = way.moved(going.shut, amount);
        part.seat = going.last;
        ++entry;
    }
}

} // namespace triggers
