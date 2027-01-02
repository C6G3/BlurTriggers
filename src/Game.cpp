#include "Game.hpp"

#include "Log.hpp"
#include "Scripts.hpp"
#include "Shared.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

namespace triggers {
namespace {

using namespace std::chrono_literals;

constexpr auto kReading = 500ms; ///< so often it looks whether the settings have changed
constexpr auto kPause = 300ms;   ///< there are no pictures of the race for so long: the game pauses

/// Races online go through the servers of others, who are strict about cheating, and nobody shall lose his account over a door. So there the
/// other players are told nothing. It is made for online as well; should the people of those servers agree, this is the only thing to change.
constexpr bool kTellsOnline = false;

/// What the bubble shows beside the text of a command.
Button buttonOf(const Command& command)
{
    switch (command.buttons.empty() ? Event::Left : command.buttons.front()) {
    case Event::Right: return Button::Right;
    case Event::Middle: return Button::Middle;
    case Event::Wheel: return Button::Wheel;
    default: return Button::Left;
    }
}

/// The steering wheel goes with the driver's hands. The game knows how far they have turned it, and leaves the wheel itself as it is.
void turnSteeringWheel(blur::DrawnCar& car)
{
    constexpr int kSteeringWheel = 17;
    constexpr float kClose = 0.05f, kMost = 7; // metres; radians
    blur::Part* wheel = nullptr;
    for (const PartName& name : otherNames({kSteeringWheel, 0}))
        if (blur::Part& part = car.parts[name.kind].places[name.place]; wheel == nullptr && part.element != nullptr)
            wheel = &part;
    const blur::Driver* driver = wheel != nullptr && !wheel->isLoose && !wheel->isGone ? blur::driverOf(car) : nullptr;
    const blur::CarRecord* record = driver != nullptr ? driver->record.get<blur::CarRecord>() : nullptr;
    if (record == nullptr || !(std::abs(driver->turned) < kMost))
        return;
    // The makers noted where the hands belong. Sideways the wheel itself is more exact: it is as wide on both sides.
    const blur::Element& element = *wheel->element;
    Vec3 middle = record->driver + record->steeringWheel;
    if (const float own = element.seat.place.x + (element.low.x + element.high.x) / 2; std::abs(own - middle.x) < kClose)
        middle.x = own;
    const float tilt = record->wheelTilt * kRadians;
    const Vec3 axis{0, std::sin(tilt), -std::cos(tilt)};
    const Frame parent = wheel->parent != nullptr && wheel->parent->element != nullptr ? wheel->parent->element->seat : Frame{};
    const Frame seat{{parent.axes.toLocal(element.seat.axes.right), parent.axes.toLocal(element.seat.axes.up), parent.axes.toLocal(element.seat.axes.forward)},
                     parent.toLocal(element.seat.place)};
    wheel->seat = seat.turnedAround(parent.toLocal(middle), parent.axes.toLocal(axis), driver->turned);
}

/// In a race the game leaves out the glass beside the driver, in every car: as if that window always were open. Here it is there and shut, and the player opens
/// it himself. So it is in all cars, because the others of a race in a local network see it, too.
void putBackTheGlass(blur::DrawnCar& car)
{
    for (blur::Part& window : car.parts[kWindow].places)
        if (window.element != nullptr && window.isShown == 0 && !window.isGone)
            blur::show(window);
}

/// The session with those who can be told something, or null.
const blur::NetSession* sessionToTell()
{
    const bool mayTell = kTellsOnline || !blur::isOnline();
    return mayTell ? blur::netSession() : nullptr;
}

} // namespace

Game::Game(const Files& files)
    : m_files(files), m_isShared(shared::mount(files.folder())), m_sounds([](const std::string& problem) { warning("{}", problem); })
{
    info("{} triggers", m_files.load({}, {}).triggers.size());
}

void Game::onCameras(const blur::Cameras& cameras, float seconds)
{
    m_painter.begin();
    const blur::Feed* feed = cameras.players != nullptr && cameras.playerCount > 0 ? cameras.players[0].feed : nullptr;
    const blur::Vehicle* followed = feed != nullptr && feed->shown != nullptr ? blur::vehicleOf(feed->vehicle) : nullptr;
    if (followed == nullptr || followed->drawn == nullptr) {
        if (!m_cars.empty())
            forgetRace();
        m_sounds.update();
        return;
    }
    meetCars(feed->vehicle, seconds);
    readSettings();
    const Settings& settings = m_current->settings();
    m_turnsWheels = settings.steeringWheel;
    readNumbers(*followed->drawn, seconds * blur::speedOfTime());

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
    const std::vector<int> held = news.held;
    letGo(news.cameUp, held);
    const Clock::time_point before = std::exchange(m_lastPicture, Clock::now());
    if (m_lastPicture - before > kPause) // meanwhile the mouse was used for something else, such as a menu
        news = {};
    if (isPlaying)
        m_pointer.update(settings.pointer, picture, news.right, news.down, static_cast<bool>(m_at), seconds);
    else
        m_pointer.hide();

    std::vector<Handle> handles;
    std::vector<Spot> spots; // the same ones
    for (const Met& met : m_cars) {
        met.car->addHandles(picture, met.isAwake, handles);
        for (int i = 0; i < static_cast<int>(met.car->triggers().size()); ++i)
            spots.push_back({met.car.get(), i});
    }
    m_at = isPlaying && m_pointer.isAwake() ? findAt(handles, spots, picture) : Spot{};
    if (m_at)
        listen(news, picture);
    letGo({}, held); // a short click comes up in the same picture

    hearOthers();
    answerScripts();
    for (const Met& met : m_cars)
        met.car->moveParts(seconds, m_camera, m_sounds);
    tellScripts();
    m_sounds.update();
    paint(picture, handles, spots, isPlaying, seconds);
    if (settings.trace)
        trace(picture, handles, spots);
}

void Game::forgetRace()
{
    letGo({}, {});
    m_cars.clear();
    m_current = m_asked = nullptr;
    m_at = m_used = {};
    m_together.forget();
    m_heard.clear();
    m_sounds.forget("");
    const std::lock_guard lock(m_mutex);
    m_orders.clear();
    m_requests.clear();
    m_known.clear();
    m_knownClips.clear();
    m_badClips.clear();
    m_knownHere.clear();
    m_numbers.reset();
}

/// Whose triggers he can use: those of his own car, wherever he is; of the one he sits in or was in last; and for a while of those that he was
/// in before. All others sleep. `followed`: the cameras follow this one.
void Game::meetCars(std::uint32_t followed, float seconds)
{
    std::erase_if(m_cars, [this](const Met& met) {
        const bool isGone = !met.car->is(blur::vehicleOf(met.car->handle()));
        if (isGone) {
            forgetTriggersOf(*met.car);
            for (Car** one : {&m_current, &m_asked})
                if (*one == met.car.get())
                    *one = nullptr;
        }
        return isGone;
    });
    const std::uint32_t own = blur::ownVehicle();
    if (std::exchange(m_own, own) != own) { // another race: the PCs of all players count from the beginning
        m_together.forget();
        m_heard.clear();
    }
    for (const std::uint32_t handle : {own, followed}) {
        const blur::Vehicle* vehicle = handle != 0 ? blur::vehicleOf(handle) : nullptr;
        if (vehicle == nullptr || vehicle->drawn == nullptr)
            continue;
        Met& met = meet(handle, *vehicle);
        met.staysAwake = met.car->settings().staysAwake + seconds;
        if (handle == followed && std::exchange(m_current, met.car.get()) != met.car.get())
            m_asked = nullptr;
    }
    for (Met& met : m_cars) {
        met.staysAwake = std::max(met.staysAwake - seconds, 0.0f);
        met.isAwake = met.staysAwake > 0 || met.car->handle() == own || met.car->handle() == followed;
    }
}

Game::Met& Game::meet(std::uint32_t handle, const blur::Vehicle& vehicle)
{
    const auto known = std::ranges::find(m_cars, handle, [](const Met& met) { return met.car->handle(); });
    if (known != m_cars.end())
        return *known;
    m_isShared = m_isShared || shared::mount(m_files.folder()); // now all plugins are there
    Met& met = m_cars.emplace_back(std::make_unique<Car>(handle, vehicle, blur::recordOf(vehicle.number), m_files));
    met.car->readSettings(m_sounds);
    return met;
}

/// Somebody may change them while the game runs.
void Game::readSettings()
{
    const Clock::time_point now = Clock::now();
    if (now - m_read < kReading)
        return;
    m_read = now;
    for (const Met& met : m_cars)
        if (met.car->hasNewSettings()) {
            forgetTriggersOf(*met.car);
            met.car->readSettings(m_sounds);
        }
}

/// It will have others, or none.
void Game::forgetTriggersOf(const Car& car)
{
    for (Spot* spot : {&m_at, &m_used})
        if (spot->car == &car)
            *spot = {};
}

/// Which trigger the pointer is at.
Game::Spot Game::findAt(const std::vector<Handle>& handles, const std::vector<Spot>& spots, const Picture& picture)
{
    const Picture::Pixel pointer = m_pointer.pixel(picture);
    const auto placeOf = [&spots](const Spot& spot) {
        const auto found = spot ? std::ranges::find(spots, spot) : spots.end();
        return found != spots.end() ? static_cast<int>(found - spots.begin()) : -1;
    };
    if (m_used) {
        const float moved = std::hypot(pointer.x - m_usedAt.x, pointer.y - m_usedAt.y);
        const int used = placeOf(m_used);
        if (used >= 0 && moved < 12 * picture.height / 1080 && handles[used].isInSight)
            return m_used;
        m_used = {};
    }
    const int found = handleAt(handles, picture, pointer, placeOf(m_at));
    return found >= 0 ? spots[found] : Spot{};
}

void Game::listen(const Input::News& news, const Picture& picture)
{
    const Trigger& trigger = *m_at->trigger;
    if (news.left)
        use(m_at, trigger.commandFor(Event::Left), Event::Left, 1);
    if (news.rightClick)
        use(m_at, trigger.commandFor(Event::Right), Event::Right, 1);
    if (news.middle)
        use(m_at, trigger.commandFor(Event::Middle), Event::Middle, 1);
    if (news.wheel != 0)
        use(m_at, trigger.commandFor(Event::Wheel), Event::Wheel, news.wheel);
    const auto isPressed = [&news](const Command& command) { return command.key != 0 && std::ranges::find(news.keys, command.key) != news.keys.end(); };
    if (isPressed(trigger))
        use(m_at, &trigger, Event::Key, 1);
    for (const Command& command : trigger.more)
        if (isPressed(command))
            use(m_at, &command, Event::Key, 1);
    if (m_at->pressed == 1) {
        m_used = m_at;
        m_usedAt = m_pointer.pixel(picture);
    }
}

/// `command` is what listens to this, or null. `notches` is how far the wheel was turned; a click counts as one.
void Game::use(Spot spot, const Command* command, Event event, float notches)
{
    if (command == nullptr)
        return;
    Car& car = *spot.car;
    const Trigger& trigger = *spot->trigger;
    spot->pressed = 1;
    spot->isOn = spot->isOn != (event != Event::Wheel);
    std::ranges::find(m_cars, &car, [](const Met& met) { return met.car.get(); })->staysAwake = car.settings().staysAwake;
    if (command->opensPart()) {
        if (!trigger.clip.empty())
            tellOthers(car, car.animate(trigger.clip, event == Event::Wheel, notches, m_sounds));
        else if (spot->on)
            tellOthers(car, car.use(*spot->on, event == Event::Wheel, notches, m_camera, m_sounds));
        return;
    }
    m_asked = &car;
    Click click{car.number(), command->script, command->function, trigger.part ? nameOf(*trigger.part) : "", event, notches, trigger.name};
    if (!command->script.empty() && !runScript(click))
        warning("\"{}\": {} can't run, that needs the plugin BlurScriptHook, 0.10 or newer", trigger.name, command->script);
    const int code = event == Event::Left ? VK_LBUTTON : event == Event::Middle ? VK_MBUTTON : event == Event::Key ? command->key : 0;
    if (!command->release.empty() && code != 0) {
        click.function = command->release;
        click.event = Event::Release;
        click.amount = 0;
        m_pressed.push_back({code, std::move(click)});
    }
}

/// Tells the scripts that want to know it what has come up, or isn't down any more. Where the pointer is now doesn't matter.
void Game::letGo(const std::vector<int>& cameUp, const std::vector<int>& held)
{
    const auto has = [](const std::vector<int>& codes, int code) { return std::ranges::find(codes, code) != codes.end(); };
    std::erase_if(m_pressed, [&](const Pressed& pressed) {
        const bool isUp = has(cameUp, pressed.code) || !has(held, pressed.code);
        if (isUp)
            runScript(pressed.then);
        return isUp;
    });
}

/// The other players of a race see it, too, when they have the plugin. What another add-on has isn't sent to them: they don't see such a clip, and
/// instead of such a sound they hear the usual one.
void Game::tellOthers(const Car& car, const std::optional<Car::Done>& done)
{
    const blur::NetSession* session = done && m_current->settings().together ? sessionToTell() : nullptr;
    const std::uint8_t number = session != nullptr ? blur::numberOf(car.handle()) : std::uint8_t{0};
    if (number == 0 || (!done->clip.empty() && !shared::isPlain(done->clip)))
        return;
    Opening how = done->how;
    for (std::string* sound : {&how.sounds.open, &how.sounds.close, &how.sounds.move})
        sound->erase(0, sound->find_last_of("\\/") + 1);
    m_together.tell(blur::ownNumber(*session), {number, done->part, how, done->amount, done->clip});
}

/// What they have moved. It can be a car nobody here has ever sat in: that one gets to know its parts now.
void Game::hearOthers()
{
    for (const Moving& moving : std::exchange(m_heard, {})) {
        const std::uint32_t handle = blur::vehicleWith(moving.car);
        const blur::Vehicle* vehicle = handle != 0 ? blur::vehicleOf(handle) : nullptr;
        if (vehicle != nullptr && vehicle->drawn != nullptr)
            meet(handle, *vehicle).car->moveLike({moving.part, moving.how, moving.amount, moving.clip}, m_camera, m_sounds);
    }
}

void Game::onNetwork(float seconds)
{
    const blur::NetSession* session = sessionToTell();
    if (session == nullptr)
        return;
    m_together.step(seconds, [session](std::span<const std::byte> message) {
        const std::uint8_t own = blur::ownNumber(*session);
        blur::forEachPlayer(*session, [&](blur::NetPlayer& player) {
            if (player.isElsewhere() && !player.isSecond)
                blur::send(player, Together::kKind, own, message);
        });
    });
}

bool Game::onMessage(const blur::NetMessage& message, std::uint8_t kind, std::uint8_t sender)
{
    if (kind != Together::kKind)
        return false;
    const bool listens = m_current != nullptr && m_current->settings().together && sessionToTell() != nullptr;
    if (std::optional<Moving> moving = listens ? m_together.hear(sender, blur::contentOf(message)) : std::nullopt)
        m_heard.push_back(*std::move(moving));
    return true;
}

bool Game::ask(Request request)
{
    const bool isThere = request.clip.empty() ? positionOf(request.part).has_value() : positionOf(request.clip).has_value();
    if (isThere) {
        const std::lock_guard lock(m_mutex);
        m_requests.push_back(std::move(request));
    }
    return isThere;
}

bool Game::move(PartName part, const Opening& how, float amount) { return ask({Request::Kind::Move, part, how, amount, {}, {}}); }

bool Game::use(PartName part, bool isWheel, float notches) { return ask({isWheel ? Request::Kind::Wheel : Request::Kind::Click, part, {}, notches, {}, {}}); }

bool Game::play(const std::string& sound, PartName part, float volume) { return ask({Request::Kind::Play, part, {}, volume, sound, {}}); }

bool Game::animate(const std::string& clip, float amount, float seconds, const std::string& sound)
{
    return !clip.empty() && ask({Request::Kind::Animate, {}, {{}, seconds, {}}, amount, sound, clip});
}

/// Whether the car the player sits in has this part. With m_mutex.
bool Game::isHere(PartName part) const
{
    return std::ranges::any_of(otherNames(part), [this](const PartName& name) { return std::ranges::find(m_knownHere, name) != m_knownHere.end(); });
}

bool Game::keepSounding(const std::string& sound, PartName part, float volume, float pitch)
{
    const std::lock_guard lock(m_mutex);
    if (!isHere(part))
        return false;
    std::erase_if(m_requests, [&](const Request& request) { return request.kind == Request::Kind::KeepSounding && request.sound == sound; });
    m_requests.push_back({.kind = Request::Kind::KeepSounding, .part = part, .how = {}, .amount = volume, .sound = sound, .clip = {}, .pitch = pitch});
    return true;
}

bool Game::hold(PartName part, const Car::Held& how)
{
    const std::lock_guard lock(m_mutex);
    if (!isHere(part))
        return false;
    // A script says it again and again, also while the game pauses.
    const auto same = std::ranges::find_if(m_requests, [part](const Request& request) { return request.kind == Request::Kind::Hold && request.part == part; });
    if (same != m_requests.end()) {
        Car::Held& held = same->held;
        held = {how.degrees ? how.degrees : held.degrees, how.line ? how.line : held.line, how.shift ? how.shift : held.shift};
    } else
        m_requests.push_back({.kind = Request::Kind::Hold, .part = part, .how = {}, .amount = 0, .sound = {}, .clip = {}, .held = how});
    return true;
}

bool Game::label(const std::string& trigger, std::vector<std::string> texts)
{
    const std::lock_guard lock(m_mutex);
    if (m_knownHere.empty())
        return false;
    std::erase_if(m_requests, [&](const Request& request) { return request.kind == Request::Kind::Label && request.trigger == trigger; });
    m_requests.push_back({.kind = Request::Kind::Label, .part = {}, .how = {}, .amount = 0, .sound = {}, .clip = {}, .held = {}, .trigger = trigger, .texts = std::move(texts)});
    return true;
}

std::optional<Game::Numbers> Game::numbers() const
{
    const std::lock_guard lock(m_mutex);
    return m_numbers;
}

/// `seconds` that have passed for the car since the picture before.
void Game::readNumbers(const blur::DrawnCar& car, float seconds)
{
    constexpr float kGravity = 9.81f, kSettles = 0.2f;
    const blur::Driver* driver = blur::driverOf(car);
    const std::lock_guard lock(m_mutex);
    Numbers now = m_numbers.value_or(Numbers{});
    if (!m_numbers)
        m_velocity = car.velocity;
    // The physics move in steps, so from one picture to the next the speed jumps or stands still. A fifth of a second evens that out.
    if (seconds > 0) {
        const Vec3 pushed = car.frame.axes.toLocal(car.velocity - m_velocity) * (1 / (seconds * kGravity));
        now.acceleration = now.acceleration + (pushed - now.acceleration) * (1 - std::exp(-seconds / kSettles));
        now.seconds += seconds;
        m_velocity = car.velocity;
    }
    const auto yes = [](bool is) { return is ? 1.0f : 0.0f; };
    now.speed = car.speed;
    now.revs = car.revs;
    now.revLimit = car.revLimit;
    now.gear = static_cast<float>(car.gear);
    now.throttle = car.throttle;
    now.brake = car.brake;
    now.steering = car.steering;
    now.hands = driver != nullptr && std::isfinite(driver->turned) ? driver->turned / kRadians : 0;
    now.isEngineOn = yes(car.revs > 0);
    now.hasLights = yes(car.hasLowBeam);
    now.hasHighBeam = yes(car.hasHighBeam);
    now.isHandbrakeOn = yes(car.isHandbrakeOn);
    now.isOnTheGround = yes(car.isOnTheGround);
    m_numbers = now;
}

std::optional<Car::Position> Game::positionOf(const std::string& clip) const
{
    std::string addOn;
    {
        const std::lock_guard lock(m_mutex);
        if (m_knownHere.empty()) // there is no car now
            return std::nullopt;
        addOn = m_knownAddOn;
    }
    const std::string key = shared::keyOf(shared::kClips, clip, addOn);
    {
        const std::lock_guard lock(m_mutex);
        if (const auto known = std::ranges::find(m_knownClips, key, &std::pair<std::string, Car::Position>::first); known != m_knownClips.end())
            return known->second;
        if (m_badClips.contains(key))
            return std::nullopt;
    }
    return shared::isThere(shared::kClips, key, addOn) ? std::optional(Car::Position{}) : std::nullopt; // the car reads it when it is played for the first time
}

std::optional<Car::Position> Game::positionOf(PartName part) const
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
    Car& car = carOfScripts();
    for (const Request& request : requests) {
        if (request.kind == Request::Kind::Hold) {
            if (const std::optional<Car::Moved> moved = m_current->partOf(request.part))
                m_current->hold(*moved, request.held);
            continue;
        }
        if (request.kind == Request::Kind::KeepSounding) {
            if (const std::optional<Car::Moved> moved = m_current->partOf(request.part))
                m_current->keepSounding(request.sound, *moved->part, request.amount, request.pitch, m_sounds);
            continue;
        }
        if (request.kind == Request::Kind::Label) {
            m_current->label(request.trigger, request.texts);
            continue;
        }
        if (request.kind == Request::Kind::Animate) {
            tellOthers(car, car.animate(request.clip, request.amount, request.how.seconds, request.sound, m_sounds));
            continue;
        }
        const std::optional<Car::Moved> moved = car.partOf(request.part);
        if (!moved)
            continue;
        switch (request.kind) {
        case Request::Kind::Move: tellOthers(car, car.move(*moved, request.how, request.amount, m_camera, m_sounds)); break;
        case Request::Kind::Play: car.play(request.sound, *moved->part, request.amount, m_camera, m_sounds); break;
        default: tellOthers(car, car.use(*moved, request.kind == Request::Kind::Wheel, request.amount, m_camera, m_sounds)); break;
        }
    }
}

void Game::tellScripts()
{
    const Car& car = carOfScripts();
    const std::lock_guard lock(m_mutex);
    m_known.clear();
    for (int kind = 0; kind < blur::kKinds; ++kind)
        for (int place = 0; place < blur::kPlaces; ++place)
            if (const blur::Part& part = car.drawn().parts[kind].places[place]; part.element != nullptr)
                m_known.push_back({{kind, place}, car.positionOf(part), car.isDrawn(part)});
    m_knownClips = car.clips();
    m_badClips = car.badClips();
    m_knownAddOn = car.addOn();
    m_knownHere.clear();
    for (int kind = 0; kind < blur::kKinds; ++kind)
        for (int place = 0; place < blur::kPlaces; ++place)
            if (m_current->drawn().parts[kind].places[place].element != nullptr)
                m_knownHere.push_back({kind, place});
    for (const Met& met : m_cars)
        for (const Car::Order& order : met.car->takeOrders())
            m_orders.push_back(order);
}

void Game::onReadyCar(blur::DrawnCar* car)
{
    if (m_turnsWheels)
        turnSteeringWheel(*car);
    putBackTheGlass(*car);
    std::vector<Car::Order> orders;
    {
        const std::lock_guard lock(m_mutex);
        std::erase_if(m_orders, [&](const Car::Order& order) {
            const bool isForThis = order.car == car;
            if (isForThis)
                orders.push_back(order);
            return isForThis;
        });
    }
    for (const Car::Order& order : orders) {
        if (order.degrees != 0)
            blur::letSwing(*order.part, 0, order.degrees * kRadians);
        else
            blur::fasten(*order.part);
    }
}

void Game::paint(const Picture& picture, const std::vector<Handle>& handles, const std::vector<Spot>& spots, bool isPlaying, float seconds)
{
    const Settings& settings = m_current->settings();
    Scene scene;
    for (std::size_t i = 0; i < spots.size(); ++i) {
        const Car& car = *spots[i].car;
        Car::Active& active = *spots[i];
        const Trigger& trigger = *active.trigger;
        if (!handles[i].isInSight) {
            // A part behind the shell loses both its dot and its last bubble on this very frame.
            active.shown = active.dot = active.pressed = 0;
            continue;
        }
        const bool isAt = spots[i] == m_at;
        const bool wasGone = active.shown == 0;
        active.shown = faded(active.shown, isAt, seconds, isAt ? 0.28f : 0.2f);
        active.pressed = faded(active.pressed, false, seconds, 0.3f);
        active.dot = faded(active.dot, settings.dots && !isAt && isPlaying && m_pointer.isInUse(), seconds, 0.25f);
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
        const std::optional<Picture::Pixel> middle = picture.pixelOf(car.drawn().frame.toWorld({0, 0.3f, 0}));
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
        bubble.colour = trigger.colour;
        bubble.rows.push_back({buttonOf(trigger), car.textOf(active, 0)});
        for (std::size_t j = 0; j < trigger.more.size(); ++j)
            bubble.rows.push_back({buttonOf(trigger.more[j]), car.textOf(active, j + 1)});
        if (trigger.opensPart() && trigger.listensTo(Event::Wheel))
            bubble.amount = car.positionOf(active).amount;
        scene.bubbles.push_back(std::move(bubble));
    }
    scene.pointer = m_pointer.pixel(picture);
    scene.pointerSize = settings.pointer.size;
    scene.isAim = settings.pointer.middle;
    scene.pointerShown = settings.pointer.middle && !m_at ? 0 : m_pointer.shown();
    m_painter.show(std::move(scene));
}

/// For finding out what is wrong: once a second, where everything is.
void Game::trace(const Picture& picture, const std::vector<Handle>& handles, const std::vector<Spot>& spots)
{
    const Clock::time_point now = Clock::now();
    if (now - m_traced < 1s)
        return;
    m_traced = now;
    const Picture::Pixel pointer = m_pointer.pixel(picture);
    info("{:.1f} degrees, {} x {}; pointer {:.0f} {:.0f} {}; thread {}", picture.fieldOfView / kRadians, picture.width, picture.height, pointer.x, pointer.y,
         m_pointer.isAwake() ? "awake" : "asleep", GetCurrentThreadId());
    for (const Met& met : m_cars) {
        const Vec3 camera = met.car->drawn().frame.toLocal(picture.camera.place);
        info("  car {}, {}, {}{}: camera {:.2f} {:.2f} {:.2f} in it", met.car->number(), met.car->handle(), met.isAwake ? "awake" : "asleep",
             met.car.get() == m_current ? ", he is in it" : "", camera.x, camera.y, camera.z);
        for (std::size_t i = 0; i < spots.size(); ++i) {
            if (spots[i].car != met.car.get() || !met.isAwake)
                continue;
            const Car::Active& active = *spots[i];
            const std::optional<Picture::Pixel> pixel = picture.pixelOf(handles[i].place);
            const Vec3 way = handles[i].place - picture.camera.place, direction = picture.through(pointer);
            info("    \"{}\"{} {} on the picture at {:.0f} {:.0f}, {:.2f} m from the camera, {:.2f} m from the pointer, open {:.2f}", active.trigger->name,
                 spots[i] == m_at ? " with the pointer," : "", handles[i].isInSight ? "in sight," : "hidden,", pixel ? pixel->x : -1, pixel ? pixel->y : -1,
                 length(way), length(way - direction * dot(way, direction)), met.car->positionOf(active).amount);
        }
    }
}

} // namespace triggers
