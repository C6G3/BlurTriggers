#include "Game.hpp"

#include "AddOn.hpp"
#include "Log.hpp"
#include "Scripts.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string_view>
#include <utility>

namespace triggers {
namespace {

using namespace std::chrono_literals;

constexpr auto kReading = 500ms; ///< so often it looks whether the settings have changed
constexpr auto kPause = 300ms;   ///< there are no pictures of the race for so long: the game pauses
constexpr float kStep = 0.125f;  ///< of the whole way, for one notch of the wheel

Box boxOf(const blur::Element& element)
{
    // A part's box is counted from its zero point. All panels have theirs in the middle of the car.
    return {element.seat.place + element.low, element.seat.place + element.high};
}

blur::Part* partOf(blur::DrawnCar& car, PartName name)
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
    const blur::Part* door = partOf(car, {kDoor, 5});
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

/// The game leaves out some parts, for example the side window of the player's driver: they never get a place in the world.
bool isDrawn(const blur::DrawnCar& car, const blur::Part& part)
{
    constexpr float kFar = 20; // metres
    return !part.isGone && length(part.shown.place - car.frame.place) < kFar;
}

/// The same place, seen from something that sits in the car.
Line seenFrom(const Frame& seat, const Line& line) { return {seat.toLocal(line.point), seat.axes.toLocal(line.direction)}; }

} // namespace

Game::Game(const Files& files) : m_files(files)
{
    m_settings = m_files.load({}, {});
    info("{} triggers", m_settings.triggers.size());
}

void Game::forgetCar()
{
    m_car = nullptr;
    m_record = nullptr;
    m_vehicle = 0;
    m_active.clear();
    m_going.clear();
    m_at = m_used = -1;
    const std::lock_guard lock(m_mutex);
    m_orders.clear();
    m_requests.clear();
    m_known.clear();
}

/// The player has another car, a race begins, or somebody has changed the settings: which triggers does the car have, and
/// where? What is open stays open.
void Game::meetCar()
{
    m_record = blur::recordOf(m_number);
    std::vector<std::string> names; // Dodge_ViperACR_Stock, and more exactly Dodge_ViperACR_Legend_III
    if (m_record != nullptr)
        for (const char* name : {m_record->picture, m_record->name})
            if (name != nullptr && std::ranges::find(names, lowered(name)) == names.end())
                names.push_back(lowered(name));
    m_at = m_used = -1;
    m_active.clear(); // it points into the old settings
    m_settings = m_files.load(names, [car = m_number](const std::string& file) { return fileOfAddOn(car, file); });
    m_cabin = cabinOf(*m_car);
    if (m_settings.trace)
        info("car {} \"{}\", cabin {:.2f} {:.2f} {:.2f} to {:.2f} {:.2f} {:.2f}", m_number, names.empty() ? "" : names.back(), m_cabin.low.x,
             m_cabin.low.y, m_cabin.low.z, m_cabin.high.x, m_cabin.high.y, m_cabin.high.z);
    m_sounds.forget();
    for (const Trigger& trigger : m_settings.triggers) {
        const auto isThis = [&](const std::string& car) { return car == std::to_string(m_number) || std::ranges::find(names, car) != names.end(); };
        if (!trigger.cars.empty() && std::ranges::none_of(trigger.cars, isThis))
            continue;
        Active active;
        active.trigger = &trigger;
        active.point = trigger.point.value_or(Vec3{});
        active.pointInside = trigger.pointInside.value_or(active.point);
        if (trigger.part) {
            blur::Part* part = partOf(*m_car, *trigger.part);
            if (part == nullptr)
                continue;
            Moved moved = movedPart(*part);
            moved.hinge = {trigger.hinge.value_or(moved.hinge.point), trigger.axis.value_or(moved.hinge.direction)};
            const Box box = boxOf(*part->element);
            active.on = moved;
            active.point = trigger.point.value_or(usualPoint(moved.name, box, moved.hinge));
            active.pointInside = trigger.pointInside.value_or(moved.name.kind == kDoor ? usualPoint(moved.name, box, moved.hinge, true) : active.point);
            const PartSounds sounds = usualOpening(moved.name).sounds;
            for (const std::string& sound : {sounds.open, sounds.close, sounds.move})
                prepareSound(sound);
        }
        if (m_settings.trace)
            info("  \"{}\" at {:.2f} {:.2f} {:.2f}, from inside at {:.2f} {:.2f} {:.2f}", trigger.name, active.point.x, active.point.y, active.point.z,
                 active.pointInside.x, active.pointInside.y, active.pointInside.z);
        m_active.push_back(std::move(active));
    }

    const std::lock_guard lock(m_mutex);
    m_known.clear();
    for (int kind = 0; kind < blur::kKinds; ++kind)
        for (int place = 0; place < blur::kPlaces; ++place)
            if (const blur::Part& part = m_car->parts[kind].places[place]; part.element != nullptr)
                m_known.push_back({{kind, place}, &part, positionOf(part), false});
}

/// A part, and the line it turns around.
Game::Moved Game::movedPart(blur::Part& part) const
{
    const PartName name = nameOfPart(*m_car, part);
    return {&part, name, usualHinge(name, boxOf(*part.element), hingeOfGame(m_record, name))};
}

void Game::onCameras(const blur::Cameras& cameras, float seconds)
{
    m_painter.begin();
    const blur::Feed* feed = cameras.players != nullptr && cameras.playerCount > 0 ? cameras.players[0].feed : nullptr;
    const blur::Vehicle* vehicle = feed != nullptr && feed->shown != nullptr ? blur::vehicleOf(feed->vehicle) : nullptr;
    if (vehicle == nullptr || vehicle->drawn == nullptr) {
        if (m_car != nullptr)
            forgetCar();
        m_sounds.update();
        return;
    }
    if (vehicle->drawn != m_car || vehicle->number != m_number || feed->vehicle != m_vehicle) {
        forgetCar();
        m_car = vehicle->drawn;
        m_number = vehicle->number;
        m_vehicle = feed->vehicle;
        meetCar();
    }
    if (const Clock::time_point now = Clock::now(); now - m_read > kReading) {
        m_read = now;
        if (m_files.hasChanged())
            meetCar();
    }

    m_camera = {axesOf(feed->shown->turn), feed->shown->position};
    Picture picture;
    picture.camera = m_camera;
    picture.fieldOfView = feed->shown->fieldOfView;
    if (m_painter.width() > 0) {
        picture.width = m_painter.width();
        picture.height = m_painter.height();
    }

    const bool isPlaying = feed->mayChange && feed->isShown;
    Input::News news = m_input.take();
    const Clock::time_point before = std::exchange(m_lastPicture, Clock::now());
    if (m_lastPicture - before > kPause) // meanwhile the mouse was used for something else, such as a menu
        news = {};
    if (isPlaying)
        m_pointer.update(m_settings.pointer, picture, news.right, news.down, m_at >= 0, seconds);
    else
        m_pointer.hide();

    const std::vector<Handle> handles = handlesIn(picture);
    m_at = isPlaying && m_pointer.isAwake() ? findAt(handles, picture) : -1;
    if (m_at >= 0) {
        Active& active = m_active[m_at];
        if (news.left)
            use(active, Event::Left, 1);
        if (news.rightClick)
            use(active, Event::Right, 1);
        if (news.middle)
            use(active, Event::Middle, 1);
        if (news.wheel != 0)
            use(active, Event::Wheel, news.wheel);
        if (std::ranges::find(news.keys, active.trigger->key) != news.keys.end())
            use(active, Event::Key, 1);
        if (active.pressed == 1) {
            m_used = m_at;
            m_usedAt = m_pointer.pixel(picture);
        }
    }

    answerScripts();
    moveParts(seconds);
    tellScripts();
    m_sounds.update();
    paint(picture, handles, isPlaying, seconds);
    if (m_settings.trace)
        trace(picture, handles);
}

/// Which trigger the pointer is at, or -1.
int Game::findAt(const std::vector<Handle>& handles, const Picture& picture)
{
    const Picture::Pixel pointer = m_pointer.pixel(picture);
    if (m_used >= 0) {
        const float moved = std::hypot(pointer.x - m_usedAt.x, pointer.y - m_usedAt.y);
        if (moved < 12 * picture.height / 1080 && handles[m_used].isInSight)
            return m_used;
        m_used = -1;
    }
    return handleAt(handles, picture, pointer, m_at);
}

/// Where the triggers are in this picture.
std::vector<Handle> Game::handlesIn(const Picture& picture) const
{
    const Vec3 camera = m_car->frame.toLocal(picture.camera.place);
    const bool isInside = isInCabin(camera);
    std::vector<Handle> handles;
    for (const Active& active : m_active) {
        const Trigger& trigger = *active.trigger;
        const blur::Part* part = active.on ? active.on->part : nullptr;
        const bool isThere = part == nullptr || isDrawn(*m_car, *part);
        const bool isShut = part != nullptr && positionOf(*part).amount < 0.05f; // what is open is seen from both sides
        const bool isRightSide = trigger.view == Trigger::View::Anywhere || (trigger.view == Trigger::View::Inside) == isInside;
        const bool isCovered = isShut && (isInside ? !isInReachFromInside(active.on->name) : isHidden(active.on->name, active.point, camera, m_cabin));
        Handle handle;
        handle.place = placeOf(active, isInside);
        handle.reach = trigger.reach;
        handle.isInSight = isThere && isRightSide && !isCovered && length(handle.place - picture.camera.place) < trigger.distance;
        handles.push_back(handle);
    }
    return handles;
}

Vec3 Game::placeOf(const Active& active, bool isInside) const
{
    const Vec3& point = isInside ? active.pointInside : active.point;
    return active.on ? active.on->part->shown.toWorld(active.on->part->element->seat.toLocal(point)) : m_car->frame.toWorld(point);
}

/// What the game's physics have counts as open.
Game::Position Game::positionOf(const blur::Part& part) const
{
    if (part.isLoose)
        return {1, 1};
    const auto going = m_going.find(&part);
    return going != m_going.end() ? Position{going->second.motion.amount(), going->second.motion.aim()} : Position{};
}

/// `notches` is how far the wheel was turned; a click counts as one.
void Game::use(Active& active, Event event, float notches)
{
    const Trigger& trigger = *active.trigger;
    if (!trigger.listensTo(event))
        return;
    active.pressed = 1;
    active.isOn = active.isOn != (event != Event::Wheel);
    if (trigger.opensPart()) {
        if (active.on)
            use(*active.on, event == Event::Wheel, notches);
    }
    else if (!trigger.script.empty() && !runScript({m_number, trigger.script, trigger.function, trigger.part ? nameOf(*trigger.part) : "", event, notches, trigger.name}))
        warning("\"{}\": {} can't run, that needs the plugin BlurScriptHook, 0.10 or newer", trigger.name, trigger.script);
}

/// What such a part does by itself: a click opens it, or shuts it again, and the wheel does it bit by bit.
void Game::use(const Moved& moved, bool isWheel, float notches)
{
    if (isInTheCabin(moved.name)) // a steering wheel doesn't open
        return;
    Opening how = usualOpening(moved.name);
    if (m_going.contains(moved.part)) // it is on some way already, perhaps on that of a script
        how.action = {};
    const float aim = positionOf(*moved.part).aim;
    if (!isWheel)
        move(moved, how, aim > 0.5f ? 0.0f : 1.0f);
    else // what has come loose is fastened first
        move(moved, how, moved.part->isLoose ? 0 : aim + notches * kStep);
}

/// `amount`: 0 is shut, 1 as far as the action goes.
void Game::move(const Moved& moved, const Opening& how, float amount)
{
    blur::Part& part = *moved.part;
    const bool opens = amount > 0.5f;
    if (part.isGone)
        return;
    // After a crash the game's physics have it, or because a script has let it go. Shutting it fastens it.
    if (part.isLoose || how.action.kind == Action::Kind::Loosen) {
        if (opens == part.isLoose)
            return;
        if (opens && part.hingeCount == 0)
            warning("the game has no hinge for {} in this car, so it can't be let go", nameOf(moved.name));
        play(opens ? how.sounds.open : how.sounds.close, middleOf(part));
        const std::lock_guard lock(m_mutex);
        m_orders.push_back({&part, opens ? how.action.degrees : 0});
        return;
    }

    auto [place, isNew] = m_going.try_emplace(&part);
    Going& going = place->second;
    if (isNew)
        going.shut = going.last = part.seat;
    if (how.action.kind != Action::Kind::None)
        going.way = {moved.hinge, how.action.kind == Action::Kind::Open ? how.action.degrees : 0, how.action.slide};
    going.seconds = how.seconds;
    going.sounds = how.sounds;
    if (going.way.slide != Vec3{} && how.sounds.move.empty()) // that is a motor, which one hears all the way
        going.sounds = {"", "", amount > 0 ? how.sounds.open : how.sounds.close};
    going.motion.moveTo(amount);
}

bool Game::ask(Request request)
{
    if (!positionOf(request.part))
        return false;
    const std::lock_guard lock(m_mutex);
    m_requests.push_back(std::move(request));
    return true;
}

bool Game::move(PartName part, const Opening& how, float amount) { return ask({Request::Kind::Move, part, how, amount, {}}); }

bool Game::use(PartName part, bool isWheel, float notches) { return ask({isWheel ? Request::Kind::Wheel : Request::Kind::Click, part, {}, notches, {}}); }

bool Game::play(const std::string& sound, PartName part, float volume) { return ask({Request::Kind::Play, part, {}, volume, sound}); }

std::optional<Game::Position> Game::positionOf(PartName part) const
{
    const std::lock_guard lock(m_mutex);
    for (const PartName& name : otherNames(part))
        if (const auto known = std::ranges::find(m_known, name, &Known::name); known != m_known.end())
            return known->isThere ? std::optional(known->position) : std::nullopt;
    return std::nullopt;
}

void Game::answerScripts()
{
    std::vector<Request> requests;
    {
        const std::lock_guard lock(m_mutex);
        requests.swap(m_requests);
    }
    for (const Request& request : requests) {
        blur::Part* part = partOf(*m_car, request.part);
        if (part == nullptr)
            continue;
        // The settings may say something else about its hinge.
        const auto same = std::ranges::find_if(m_active, [&](const Active& active) { return active.on && active.on->part == part; });
        const Moved moved = same != m_active.end() ? *same->on : movedPart(*part);
        switch (request.kind) {
        case Request::Kind::Move:
            for (const std::string& sound : {request.how.sounds.open, request.how.sounds.close, request.how.sounds.move})
                prepareSound(sound);
            move(moved, request.how, request.amount);
            break;
        case Request::Kind::Play:
            prepareSound(request.sound);
            play(request.sound, middleOf(*part), request.amount);
            break;
        default:
            use(moved, request.kind == Request::Kind::Wheel, request.amount);
            break;
        }
    }
}

void Game::tellScripts()
{
    const std::lock_guard lock(m_mutex);
    for (Known& known : m_known) {
        known.position = positionOf(*known.part);
        known.isThere = isDrawn(*m_car, *known.part);
    }
}

/// Reads it now, so that nothing has to wait when it is heard.
void Game::prepareSound(const std::string& sound)
{
    if (sound.empty() || m_sounds.has(sound))
        return;
    const std::optional<std::string> content = m_files.sound(sound);
    if (!content)
        warning("there is no sound {}", sound);
    m_sounds.add(sound, content.value_or(""));
}

void Game::play(const std::string& sound, const Vec3& place, float volume)
{
    if (!sound.empty())
        m_sounds.play(sound, heardFrom(m_camera, place, m_settings.volume * volume));
}

/// Puts every part that is on its way, or open, where it belongs in this picture.
void Game::moveParts(float seconds)
{
    constexpr float kAjar = 0.1f;
    for (auto entry = m_going.begin(); entry != m_going.end();) {
        auto& [part, going] = *entry;
        const bool wasPutBack = part->seat != going.last; // by the game: a new race with the same car, or a repair
        const bool hasCrashed = part->isLoose || part->isGone;
        const bool hasMotor = !going.sounds.move.empty() || going.way.slide != Vec3{};
        const float before = going.motion.amount();
        going.motion.update(seconds, going.seconds, hasMotor ? Motion::Drive::Motor : Motion::Drive::Push);
        const float amount = going.motion.amount();
        if (!wasPutBack && !hasCrashed) {
            if (before == 0 && amount > 0 && going.motion.aim() > 0)
                play(going.sounds.open, middleOf(*part));
            if (amount == 0 && std::exchange(going.isAjar, false))
                play(going.sounds.close, middleOf(*part));
            going.isAjar = going.isAjar || amount > kAjar;
            if (!going.sounds.move.empty() && seconds > 0 && !going.motion.isAtRest())
                m_sounds.keepPlaying(part, going.sounds.move, heardFrom(m_camera, middleOf(*part), m_settings.volume));
        }
        const bool isShut = going.motion.isAtRest() && amount == 0;
        if (wasPutBack || hasCrashed || isShut) {
            if (!wasPutBack)
                part->seat = going.shut;
            entry = m_going.erase(entry);
            continue;
        }

        // The way is known in the car, the seat in what the part hangs on.
        const Frame parent = part->parent != nullptr && part->parent->element != nullptr ? part->parent->element->seat : Frame{};
        Way way = going.way;
        if (way.hinge)
            way.hinge = seenFrom(parent, *way.hinge);
        way.slide = parent.axes.toLocal(way.slide);
        going.last = way.moved(going.shut, amount);
        part->seat = going.last;
        ++entry;
    }
}

void Game::onReadyCar(const blur::DrawnCar* car)
{
    if (car != m_car)
        return;
    std::vector<Order> orders;
    {
        const std::lock_guard lock(m_mutex);
        orders.swap(m_orders);
    }
    for (const Order& order : orders) {
        if (order.degrees != 0)
            blur::letSwing(*order.part, 0, order.degrees * kRadians);
        else
            blur::fasten(*order.part);
    }
}

void Game::paint(const Picture& picture, const std::vector<Handle>& handles, bool isPlaying, float seconds)
{
    Scene scene;
    for (int i = 0; i < static_cast<int>(m_active.size()); ++i) {
        Active& active = m_active[i];
        const Trigger& trigger = *active.trigger;
        const bool isAt = i == m_at;
        const bool wasGone = active.shown == 0;
        active.shown = faded(active.shown, isAt, seconds, isAt ? 0.28f : 0.2f);
        active.pressed = faded(active.pressed, false, seconds, 0.3f);
        active.dot = faded(active.dot, m_settings.dots && !isAt && isPlaying && m_pointer.isInUse() && handles[i].isInSight, seconds, 0.25f);
        const std::optional<Picture::Pixel> pixel = picture.pixelOf(handles[i].place);
        if (!pixel || (active.shown == 0 && active.dot == 0))
            continue;
        const float distance = length(handles[i].place - picture.camera.place);
        const float size = std::clamp(4.2f / std::max(distance, 0.1f), 0.72f, Painter::kLargest);
        if (active.dot > 0)
            scene.dots.push_back({*pixel, trigger.size, size, active.dot, trigger.colour});
        if (active.shown == 0)
            continue;
        // Away from the middle of the car, as long as there is room on that side.
        const std::optional<Picture::Pixel> middle = picture.pixelOf(m_car->frame.toWorld({0, 0.3f, 0}));
        const float room = 330 * picture.height / 1080 * size * trigger.size;
        if (wasGone)
            active.toTheLeft = middle && pixel->x < middle->x;
        if (active.toTheLeft && pixel->x < room)
            active.toTheLeft = false;
        else if (!active.toTheLeft && pixel->x > picture.width - room)
            active.toTheLeft = true;

        Scene::Bubble bubble;
        bubble.point = *pixel;
        bubble.scale = trigger.size;
        bubble.size = size;
        bubble.toTheLeft = active.toTheLeft;
        bubble.shown = active.shown;
        bubble.pressed = active.pressed;
        bubble.text = isOpen(active) ? trigger.textOpen : trigger.textShut;
        bubble.colour = trigger.colour;
        switch (trigger.buttons.empty() ? Event::Left : trigger.buttons.front()) {
        case Event::Right: bubble.button = Button::Right; break;
        case Event::Middle: bubble.button = Button::Middle; break;
        case Event::Wheel: bubble.button = Button::Wheel; break;
        default: break;
        }
        if (active.opensPart() && trigger.listensTo(Event::Wheel))
            bubble.amount = positionOf(*active.on->part).amount;
        scene.bubbles.push_back(std::move(bubble));
    }
    scene.pointer = m_pointer.pixel(picture);
    scene.pointerSize = m_settings.pointer.size;
    scene.isAim = m_settings.pointer.middle;
    scene.pointerShown = m_settings.pointer.middle && m_at < 0 ? 0 : m_pointer.shown();
    m_painter.show(std::move(scene));
}

/// For finding out what is wrong: once a second, where everything is.
void Game::trace(const Picture& picture, const std::vector<Handle>& handles)
{
    const Clock::time_point now = Clock::now();
    if (now - m_traced < 1s)
        return;
    m_traced = now;
    const Vec3 camera = m_car->frame.toLocal(picture.camera.place);
    const Picture::Pixel pointer = m_pointer.pixel(picture);
    info("camera {:.2f} {:.2f} {:.2f} in the car, {:.1f} degrees, {} x {}; pointer {:.0f} {:.0f} {}; at {}; thread {}", camera.x, camera.y, camera.z,
         picture.fieldOfView / kRadians, picture.width, picture.height, pointer.x, pointer.y, m_pointer.isAwake() ? "awake" : "asleep", m_at, GetCurrentThreadId());
    for (std::size_t i = 0; i < handles.size(); ++i) {
        const std::optional<Picture::Pixel> pixel = picture.pixelOf(handles[i].place);
        const Vec3 way = handles[i].place - picture.camera.place;
        const Vec3 direction = picture.through(pointer);
        info("  {} \"{}\" {} on the picture at {:.0f} {:.0f}, {:.2f} m from the camera, {:.2f} m from the pointer, open {:.2f}", i, m_active[i].trigger->name,
             handles[i].isInSight ? "in sight," : "hidden,", pixel ? pixel->x : -1, pixel ? pixel->y : -1, length(way),
             length(way - direction * dot(way, direction)), m_active[i].on ? positionOf(*m_active[i].on->part).amount : 0);
    }
}

} // namespace triggers
