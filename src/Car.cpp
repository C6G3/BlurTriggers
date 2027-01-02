#include "Car.hpp"

#include "AddOn.hpp"
#include "Log.hpp"
#include "Shared.hpp"
#include "Text.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <string_view>
#include <utility>

namespace triggers {
namespace {

constexpr float kStep = 0.125f; ///< of the whole way, for one notch of the wheel
constexpr const char* kSoundOfClips = "small motor.wav"; ///< when nobody says anything else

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

/// How a sound arrives at the camera. `volume` is that of a sound which is near.
wav::Heard heardFrom(const Frame& camera, const Vec3& place, float volume)
{
    constexpr float kNear = 3; // metres. Twice as far away it is half as loud
    const Vec3 way = place - camera.place;
    return {volume * std::min(kNear / std::max(length(way), kNear), 1.0f), dot(normalized(way, camera.axes.forward), camera.axes.right)};
}

/// The same way, seen from what the part hangs on: a way is known in the car, but the seat of a part in its parent.
Way seenFromParent(const blur::Part& part, Way way)
{
    const Frame seat = part.parent != nullptr && part.parent->element != nullptr ? part.parent->element->seat : Frame{};
    if (way.hinge)
        way.hinge = Line{seat.toLocal(way.hinge->point), seat.axes.toLocal(way.hinge->direction)};
    way.slide = seat.axes.toLocal(way.slide);
    return way;
}

/// What an action means for this part.
Way wayOf(const Car::Moved& moved, const Action& action)
{
    switch (action.kind) {
    case Action::Kind::Open: return {moved.hinge, action.degrees, {}};
    case Action::Kind::Slide: return {std::nullopt, 0, action.slide};
    case Action::Kind::Lower: return wayIntoTheDoor(moved.name, boxOf(*moved.part->element));
    default: return {};
    }
}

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

void Car::readSettings(wav::Player& sounds)
{
    const std::vector<std::string> names = namesOf(m_record);
    m_active.clear(); // it points into the old settings
    m_panels.clear();
    for (const Kind kind : {kDoor, kBonnet, kBoot}) {
        for (const blur::Part& panel : m_drawn->parts[kind].places) {
            if (panel.element != nullptr)
                m_panels.push_back(&panel);
        }
    }
    m_settings = m_files.load(names, [car = m_number](const std::string& file) { return fileOfAddOn(car, file); },
                              [car = m_number](const std::string& folder) { return folderOfAddOn(car, folder); }, shared::addOnOf(m_number));
    if (m_settings.trace)
        info("car {} \"{}\", cabin {:.2f} {:.2f} {:.2f} to {:.2f} {:.2f} {:.2f}", m_number, names.empty() ? "" : names.back(), m_cabin.low.x,
             m_cabin.low.y, m_cabin.low.z, m_cabin.high.x, m_cabin.high.y, m_cabin.high.z);
    sounds.forget(soundOf("")); // they may have changed, too
    readClips();
    for (Trigger& trigger : m_settings.triggers) {
        const auto isThis = [&](const std::string& car) { return car == std::to_string(m_number) || std::ranges::find(names, car) != names.end(); };
        if (!trigger.cars.empty() && std::ranges::none_of(trigger.cars, isThis))
            continue;
        if (!trigger.clip.empty()) {
            const std::string asked = std::exchange(trigger.clip, keyOfClip(trigger.clip));
            if (clipFor(trigger.clip) == nullptr) {
                warning("\"{}\" is left out: {}", trigger.name, m_badClips.contains(trigger.clip) ? asked + " can't move this car" : whyNoClip(asked));
                continue;
            }
        }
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
    return {&part, name, usualHinge(name, boxOf(*part.element), hingeOfGame(m_record, name), m_record != nullptr ? m_record->wheelTilt : 0)};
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

/// The game leaves out some parts: they never get a place in the world.
bool Car::isDrawn(const blur::Part& part) const
{
    constexpr float kFar = 20; // metres
    return !part.isGone && length(part.shown.place - m_drawn->frame.place) < kFar;
}

bool Car::covered(const Active& active, bool inside, const Vec3& eye, const Vec3& localEye, const Vec3& target) const
{
    const blur::Part* own = active.on ? active.on->part : nullptr;
    // Once it starts opening (or while closing), one must still be able to reach it from either side.
    const auto awayFromShut = [](Position p) { return p.amount > 0.0001f || p.aim > 0.0001f; };
    if ((own && awayFromShut(positionOf(*own))) || (!active.trigger->clip.empty() && awayFromShut(positionOf(active))))
        return false;

    const PartName name = active.on ? active.on->name : PartName{};
    const Vec3 localTarget = m_drawn->frame.toLocal(target);
    if (inside) {
        // Don't offer a shut door through the opposite one, even very close to the glass.
        // A separate switch in the middle of the dashboard isn't a door handle.
        if (onFarSide(name, localTarget, localEye) && std::abs(localTarget.x) > 0.12f)
            return true;
        if (own && !active.trigger->pointInside && active.trigger->view != Trigger::View::Inside && !isInReachFromInside(name))
            return true;
    } else if (isHidden(name, localTarget, localEye, m_cabin)) {
        return true;
    }

    for (const blur::Part* panel : m_panels) {
        if (panel == own || (own && panel == own->parent) || panel->element == nullptr || !isDrawn(*panel))
            continue;
        const Box bounds{panel->element->low, panel->element->high};
        if (crossesPanel(panel->shown.toLocal(eye), panel->shown.toLocal(target), bounds))
            return true;
    }
    return false;
}

void Car::addHandles(const Picture& picture, bool isAwake, std::vector<Handle>& handles) const
{
    const Vec3& eye = picture.camera.place;
    const Vec3 camera = m_drawn->frame.toLocal(eye);
    const bool isInside = isInCabin(camera);
    for (const Active& active : m_active) {
        const Trigger& trigger = *active.trigger;
        const blur::Part* part = active.on ? active.on->part : nullptr;
        const bool isThere = isAwake && (!part || isDrawn(*part));
        const bool correctView = trigger.view == Trigger::View::Anywhere || (trigger.view == Trigger::View::Inside) == isInside;
        Handle handle;
        handle.place = placeOf(active, isInside);
        handle.reach = trigger.reach;
        handle.isInSight = isThere && correctView && length(handle.place - eye) < trigger.distance
            && !covered(active, isInside, eye, camera, handle.place);
        handles.push_back(handle);
    }
}

Vec3 Car::placeOf(const Active& active, bool isInside) const
{
    const Vec3& point = isInside ? active.pointInside : active.point;
    // A lever for the bonnet, or a switch for the roof, stays where it is.
    const bool isLever = isInside && active.trigger->pointInside && active.on && !isInReachFromInside(active.on->name);
    return active.on && !isLever ? active.on->part->shown.toWorld(active.on->part->element->seat.toLocal(point)) : m_drawn->frame.toWorld(point);
}

/// What the game's physics have counts as open.
Car::Position Car::positionOf(const blur::Part& part) const
{
    if (part.isLoose)
        return {1, 1};
    const auto going = m_going.find(&part);
    Position position = going != m_going.end() ? Position{going->second.motion.amount(), going->second.motion.aim()} : Position{};
    for (const auto& [name, playing] : m_clips)
        if (std::ranges::find(playing.moves, &part, &Playing::Moves::part) != playing.moves.end())
            position = {std::max(position.amount, playing.position.amount), std::max(position.aim, playing.position.aim)};
    return position;
}

Car::Position Car::positionOf(const Active& active) const
{
    if (const Playing* playing = clipNamed(active.trigger->clip))
        return playing->position;
    return active.opensPart() ? positionOf(*active.on->part) : Position{};
}

bool Car::isOpen(const Active& active) const { return active.opensPart() || !active.trigger->clip.empty() ? positionOf(active).aim > 0.5f : active.isOn; }

std::optional<Car::Done> Car::use(const Moved& moved, bool isWheel, float notches, const Frame& camera, wav::Player& sounds)
{
    if (isInTheCabin(moved.name)) // a steering wheel doesn't open
        return std::nullopt;
    Opening how = usualOpening(moved.name);
    const auto going = m_going.find(moved.part);
    if (going != m_going.end()) // it is on some way already, perhaps on that of a script
        how.action = {};
    const float aim = moved.part->isLoose ? 1.0f : going != m_going.end() ? going->second.motion.aim() : 0.0f;
    if (!isWheel)
        return move(moved, how, aim > 0.5f ? 0.0f : 1.0f, camera, sounds);
    // What has come loose is fastened first.
    return move(moved, how, moved.part->isLoose ? 0 : aim + notches * kStep, camera, sounds);
}

std::optional<Car::Done> Car::move(const Moved& moved, const Opening& how, float amount, const Frame& camera, wav::Player& sounds)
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
        return Done{moved.name, how, opens ? 1.0f : 0.0f, ""};
    }

    Going& going = m_going[&part];
    if (how.action.kind != Action::Kind::None) {
        going.action = how.action;
        going.way = wayOf(moved, how.action);
    }
    going.seconds = how.seconds;
    going.sounds = how.sounds;
    if (going.action.hasMotor() && how.sounds.move.empty()) // that one hears all the way
        going.sounds = {"", "", amount > 0 ? how.sounds.open : how.sounds.close};
    going.motion.moveTo(amount);
    return Done{moved.name, {going.action, how.seconds, how.sounds}, going.motion.aim(), ""};
}

void Car::moveLike(const Done& done, const Frame& camera, wav::Player& sounds)
{
    const auto instead = [this](std::string& sound, const std::string& ours) {
        if (!sound.empty() && !m_files.sound(sound))
            sound = ours;
    };
    Opening how = done.how;
    if (!done.clip.empty()) {
        instead(how.sounds.move, kSoundOfClips);
        animate(done.clip, done.amount, how.seconds, how.sounds.move, sounds);
        return;
    }
    const std::optional<Moved> moved = partOf(done.part);
    if (!moved)
        return;
    const Opening usual = usualOpening(moved->name, how.action.kind != Action::Kind::None ? std::optional(how.action) : std::nullopt);
    instead(how.sounds.open, usual.sounds.open);
    instead(how.sounds.close, usual.sounds.close);
    instead(how.sounds.move, usual.sounds.move);
    move(*moved, how, done.amount, camera, sounds);
}

/// An add-on car can have a sound of the same name as another one.
std::string Car::soundOf(const std::string& sound) const { return std::format("{}/{}", m_number, sound); }

/// Reads it now, so that nothing has to wait when it is heard.
void Car::prepare(const std::string& sound, wav::Player& sounds) const
{
    if (sound.empty() || sounds.has(soundOf(sound)))
        return;
    const std::optional<std::string> content = m_files.sound(sound);
    if (!content)
        warning("{}", shared::whyNot(shared::kSounds, sound, m_files.addOn(), m_files.folder()));
    sounds.add(soundOf(sound), content.value_or(""));
}

void Car::play(const std::string& sound, const blur::Part& part, float volume, const Frame& camera, wav::Player& sounds) const
{
    if (sound.empty())
        return;
    prepare(sound, sounds);
    sounds.play(soundOf(sound), heardFrom(camera, middleOf(part), m_settings.volume * volume));
}

void Car::keepSounding(const std::string& sound, const blur::Part& part, float volume, float pitch, wav::Player& sounds)
{
    const std::string name = lowered(sound);
    if (volume <= 0 && !m_humming.contains(name))
        return;
    prepare(name, sounds);
    Humming& humming = m_humming.try_emplace(name, Humming{.pitch = pitch}).first->second;
    humming.part = &part;
    humming.wantedVolume = std::clamp(volume, 0.0f, 1.0f);
    humming.wantedPitch = std::clamp(pitch, 0.25f, 4.0f);
}

void Car::hum(float seconds, const Frame& camera, wav::Player& sounds)
{
    constexpr float kSoftly = 0.25f, kGone = 0.004f, kThroughGlass = 0.2f;
    if (seconds <= 0) // the race stands still, and so does this
        return;
    const float share = 1 - std::exp(-seconds / kSoftly), walls = isInCabin(m_drawn->frame.toLocal(camera.place)) ? 1 : kThroughGlass;
    std::erase_if(m_humming, [&](auto& entry) {
        auto& [sound, humming] = entry;
        humming.volume += (humming.wantedVolume - humming.volume) * share;
        humming.pitch += (humming.wantedPitch - humming.pitch) * share;
        if (humming.wantedVolume == 0 && humming.volume < kGone)
            return true;
        wav::Heard heard = heardFrom(camera, middleOf(*humming.part), m_settings.volume * humming.volume * walls);
        heard.pitch = humming.pitch;
        sounds.keepPlaying(&humming, soundOf(sound), heard);
        return false;
    });
}

void Car::hold(const Moved& moved, const Held& how)
{
    Way& way = m_held.try_emplace(moved.part, Way{moved.hinge, 0, {}}).first->second;
    way.degrees = how.degrees.value_or(way.degrees);
    way.slide = how.shift.value_or(way.slide);
    if (how.line)
        way.hinge = how.line;
}

void Car::label(const std::string& trigger, std::vector<std::string> texts)
{
    if (texts.empty())
        m_labels.erase(lowered(trigger));
    else
        m_labels[lowered(trigger)] = std::move(texts);
}

std::string Car::textOf(const Active& active, std::size_t command) const
{
    const auto known = m_labels.find(lowered(active.trigger->name));
    if (known != m_labels.end() && command < known->second.size() && !known->second[command].empty())
        return known->second[command];
    const Command& own = command == 0 ? *active.trigger : active.trigger->more[command - 1];
    return isOpen(active) ? own.textOpen : own.textShut;
}

void Car::moveParts(float seconds, const Frame& camera, wav::Player& sounds)
{
    forgetWhatTheGameHasMoved();
    moveGoing(seconds, camera, sounds);
    moveClips(seconds, camera, sounds);
    hum(seconds, camera, sounds);

    // Everything that moves a part adds to where it sits when it is shut.
    std::map<blur::Part*, Frame, std::less<>> seats;
    const auto seatOf = [&](blur::Part& part) -> Frame& {
        const auto known = m_seats.try_emplace(&part, Seat{part.seat, part.seat}).first;
        return seats.try_emplace(&part, known->second.shut).first->second;
    };
    for (const auto& [part, going] : m_going) {
        const Way way = seenFromParent(*part, going.way);
        Frame& seat = seatOf(*part);
        seat = way.moved(seat, going.motion.amount());
    }
    for (const auto& [part, how] : m_held) {
        if (part->isLoose || part->isGone)
            continue;
        Frame& seat = seatOf(*part);
        seat = seenFromParent(*part, how).moved(seat, 1);
    }
    for (const auto& [name, playing] : m_clips) {
        if (playing.isAtBeginning())
            continue;
        for (const Playing::Moves& moves : playing.moves) {
            if (moves.part->isLoose || moves.part->isGone) // the game's physics have it
                continue;
            Frame& seat = seatOf(*moves.part);
            seat = playing.clip.tracks()[moves.track].at(playing.position.amount).of(seat);
        }
    }
    std::erase_if(m_seats, [&](auto& entry) {
        auto& [part, seat] = entry;
        const auto now = seats.find(part);
        part->seat = seat.last = now != seats.end() ? now->second : seat.shut;
        return now == seats.end();
    });
}

/// A crash has loosened a part, or taken it away: from now on the game's physics move it. Or the game has put it back, in a new race with the
/// same car or by a repair: then it is shut.
void Car::forgetWhatTheGameHasMoved()
{
    std::erase_if(m_seats, [this](const auto& entry) {
        const auto& [part, seat] = entry;
        const bool wasPutBack = part->seat != seat.last, hasCrashed = part->isLoose || part->isGone;
        if (!wasPutBack && !hasCrashed)
            return false;
        m_going.erase(part);
        if (!wasPutBack)
            part->seat = seat.shut;
        else if (!hasCrashed)
            for (auto& [name, playing] : m_clips)
                if (std::ranges::find(playing.moves, part, &Playing::Moves::part) != playing.moves.end())
                    playing.position = {};
        return true;
    });
}

void Car::moveGoing(float seconds, const Frame& camera, wav::Player& sounds)
{
    constexpr float kAjar = 0.1f;
    std::erase_if(m_going, [&](auto& entry) {
        blur::Part& part = *entry.first;
        Going& going = entry.second;
        const bool hasMotor = !going.sounds.move.empty() || going.action.hasMotor();
        const float before = going.motion.amount();
        going.motion.update(seconds, going.seconds, hasMotor ? Motion::Drive::Motor : Motion::Drive::Push);
        const float amount = going.motion.amount();
        if (before == 0 && amount > 0 && going.motion.aim() > 0)
            play(going.sounds.open, part, 1, camera, sounds);
        if (amount == 0 && std::exchange(going.isAjar, false))
            play(going.sounds.close, part, 1, camera, sounds);
        going.isAjar = going.isAjar || amount > kAjar;
        if (!going.sounds.move.empty() && seconds > 0 && !going.motion.isAtRest())
            sounds.keepPlaying(&part, soundOf(going.sounds.move), heardFrom(camera, middleOf(part), m_settings.volume));
        return going.motion.isAtRest() && amount == 0;
    });
}

// The clips ------------------------------------------------------------------------------------

void Car::readClips()
{
    if (std::ranges::any_of(m_clips, [](const auto& entry) { return !entry.second.isAtBeginning(); })) // one of them is being used
        return;
    m_clips.clear();
    m_badClips.clear();
    for (const auto& [name, content] : m_files.clips())
        addClip(name, content);
}

/// `key` is as in m_clips. What can't be used is only tried once.
void Car::addClip(const std::string& key, const std::string& content)
{
    try {
        Playing playing{.clip = Clip(content), .moves = {}, .position = {}, .seconds = 1, .sound = {}};
        const std::vector<Clip::Track>& tracks = playing.clip.tracks();
        std::string others;
        for (std::size_t i = 0; i < tracks.size(); ++i) {
            const std::optional<PartName> part = partCalled(tracks[i].part());
            blur::Part* moved = part ? partIn(*m_drawn, *part) : nullptr;
            if (moved != nullptr && tracks[i].moves())
                playing.moves.push_back({moved, i});
            else if (tracks[i].moves())
                others += (others.empty() ? "" : ", ") + tracks[i].part();
        }
        if (!others.empty())
            warning("{} also moves {}, which this car hasn't got as a part that can move", key, others);
        if (!playing.moves.empty()) {
            m_clips.emplace(key, std::move(playing));
            return;
        }
        warning("{} moves nothing in this car", key);
    } catch (const std::exception& error) {
        warning("the clip {} can't be used: {}", key, error.what());
    }
    m_badClips.insert(key);
}

std::string Car::keyOfClip(const std::string& name) const { return shared::keyOf(shared::kClips, name, m_files.addOn()); }

std::string Car::whyNoClip(const std::string& name) const { return shared::whyNot(shared::kClips, name, m_files.addOn(), m_files.folder()); }

const Car::Playing* Car::clipNamed(const std::string& key) const
{
    const auto found = m_clips.find(key);
    return found != m_clips.end() ? &found->second : nullptr;
}

/// Reads it when it is one that this car only borrows, and somebody asks for it for the first time. Null when there is none, or when it can't be used.
Car::Playing* Car::clipFor(const std::string& key)
{
    if (!m_clips.contains(key) && !m_badClips.contains(key))
        if (const std::optional<std::string> content = m_files.clip(key))
            addClip(key, *content);
    const auto found = m_clips.find(key);
    return found != m_clips.end() ? &found->second : nullptr;
}

std::optional<Car::Done> Car::animate(const std::string& clip, float amount, float seconds, const std::string& sound, wav::Player& sounds)
{
    constexpr float kShortest = 0.05f; // seconds
    const std::string key = keyOfClip(clip);
    Playing* const found = clipFor(key);
    if (found == nullptr)
        return std::nullopt;
    Playing& playing = *found;
    prepare(sound, sounds);
    playing.position.aim = std::clamp(amount, 0.0f, 1.0f);
    playing.seconds = std::max(seconds > 0 ? seconds : playing.clip.seconds(), kShortest);
    playing.sound = sound;
    return Done{{}, {{}, playing.seconds, {"", "", sound}}, playing.position.aim, key};
}

std::optional<Car::Done> Car::animate(const std::string& clip, bool isWheel, float notches, wav::Player& sounds)
{
    const Playing* playing = clipFor(keyOfClip(clip));
    if (playing == nullptr)
        return std::nullopt;
    const float aim = playing->position.aim;
    return animate(clip, isWheel ? aim + notches * kStep : aim > 0.5f ? 0.0f : 1.0f, 0, kSoundOfClips, sounds);
}

std::vector<std::pair<std::string, Car::Position>> Car::clips() const
{
    std::vector<std::pair<std::string, Position>> all;
    for (const auto& [name, playing] : m_clips)
        all.emplace_back(name, playing.position);
    return all;
}

void Car::moveClips(float seconds, const Frame& camera, wav::Player& sounds)
{
    for (auto& [name, playing] : m_clips) {
        auto& [amount, aim] = playing.position;
        if (!playing.isMoving())
            continue;
        const float step = seconds / playing.seconds;
        amount = aim > amount ? std::min(amount + step, aim) : std::max(amount - step, aim);
        if (!playing.sound.empty() && seconds > 0)
            sounds.keepPlaying(&playing, soundOf(playing.sound), heardFrom(camera, middleOf(*playing.moves.front().part), m_settings.volume));
    }
}

} // namespace triggers
