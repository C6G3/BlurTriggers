#include "Parts.hpp"

#include "SettingsTree.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <mutex>
#include <utility>

namespace triggers {
namespace {

struct Named {
    std::string_view name;
    int number;
};

/// Wheels aren't here: they turn all the time anyway.
constexpr Named kKindNames[] = {
    {"Bonnet", kBonnet},     {"Boot", kBoot},         {"Door", kDoor},           {"Wing", 12},           {"Bumper", 13},
    {"Mirror", kMirror},     {"Exhaust", 15},         {"LicensePlate", 16},      {"SteeringWheel", 17},  {"HandBrake", 18},
    {"GearStick", 19},       {"PaddleShift", kPaddle},     {"SignalStalk", 21},       {"Window", kWindow},    {"WindowInterior", 23},
    {"Wiper", 24},           {"HeadLight", 26},       {"RearLight", 27},         {"FogLight", 28},       {"BrakeLight", 29},
    {"ReverseLight", 30},    {"RunningLight", 31},    {"SignalLight", 32},       {"RearAndBrakeLight", 33},
    {"HeadLightCover", 34},  {"FogLightCover", 35},   {"RearLightCover", 36},
};

enum Place : int { kNoPlace, kFrontLeft, kFrontRight, kBackLeft, kBackRight, kLeft, kRight, kCentre, kFront, kBack };

constexpr Named kPlaceNames[] = {
    {"FrontLeft", kFrontLeft}, {"FrontRight", kFrontRight}, {"BackLeft", kBackLeft}, {"BackRight", kBackRight}, {"Left", kLeft},
    {"Right", kRight},         {"Centre", kCentre},         {"Front", kFront},       {"Back", kBack},           {"Top", 10},
    {"TopLeft", 11},           {"TopRight", 12},            {"Bottom", 13},          {"BottomLeft", 14},        {"BottomRight", 15},
};

std::string_view nameIn(const auto& names, int number)
{
    const auto* found = std::ranges::find(names, number, &Named::number);
    return found != std::end(names) ? found->name : std::string_view();
}

bool isLeft(PartName part) { return part.place == kLeft || part.place == kFrontLeft || part.place == kBackLeft; }

/// SteeringWheel, HandBrake, GearStick, PaddleShift, SignalStalk, WindowInterior.
constexpr int kInTheCabin[] = {17, 18, 19, 20, 21, 23};
/// Those of them that have room for names of our own.
constexpr int kWithOwn[] = {18, 19, 20, 21};

bool isOwn(PartName part) { return part.place >= kFirstOwnPlace && std::ranges::find(kWithOwn, part.kind) != std::end(kWithOwn); }

std::mutex g_ownMutex;
std::map<std::pair<int, int>, std::string> g_own;

} // namespace

void callIt(PartName part, std::string_view name)
{
    const std::lock_guard lock(g_ownMutex);
    g_own.try_emplace({part.kind, part.place}, name);
}

std::optional<PartName> partNamed(std::string_view text)
{
    if (text.starts_with("e_") || text.starts_with("E_"))
        text.remove_prefix(2);
    const std::string wanted = settings::lettersOf(text);
    for (const Named& kind : kKindNames) { // "engineblock" is none of them, and the plugin asks BlurAddOns then: partCalled()
        const std::string name = settings::lettersOf(kind.name);
        if (!wanted.starts_with(name))
            continue;
        const std::string rest = wanted.substr(name.size());
        if (rest.empty())
            return PartName{kind.number, kNoPlace};
        for (const Named& place : kPlaceNames)
            if (settings::lettersOf(place.name) == rest)
                return PartName{kind.number, place.number};
    }
    return std::nullopt;
}

std::string nameOf(PartName part)
{
    if (isOwn(part)) {
        const std::lock_guard lock(g_ownMutex);
        if (const auto known = g_own.find({part.kind, part.place}); known != g_own.end())
            return known->second;
    }
    std::string name(nameIn(kKindNames, part.kind));
    if (const std::string_view place = nameIn(kPlaceNames, part.place); !place.empty())
        name.append(" ").append(place);
    return name;
}

std::vector<PartName> otherNames(PartName part)
{
    constexpr std::array<std::array<int, 2>, 3> kAlike = {{{kLeft, kFrontLeft}, {kRight, kFrontRight}, {kNoPlace, kCentre}}};
    std::vector<PartName> names{part};
    if (isOwn(part)) // its number means nothing
        return names;
    for (const auto& [one, other] : kAlike) {
        if (part.place == one)
            names.push_back({part.kind, other});
        if (part.place == other)
            names.push_back({part.kind, one});
    }
    if (part.place == kNoPlace && (part.kind == kBonnet || part.kind == kBoot))
        names.push_back({part.kind, part.kind == kBonnet ? kFront : kBack});
    return names;
}

Line usualHinge(PartName part, const Box& box, const std::optional<Line>& ofGame, float wheelTilt)
{
    constexpr Vec3 kUp{0, 1, 0}, kDown{0, -1, 0};
    constexpr float kEdge = 0.05f; // a hinge sits a little inside of the edge
    const Vec3 middle = box.middle();
    const float outerSide = isLeft(part) ? box.low.x : box.high.x, inwards = isLeft(part) ? 1.0f : -1.0f;
    switch (part.kind) {
    case kDoor: {
        // Upright, just inside of its front edge and of the car's skin. (The rat rod's doors hang at the back.)
        constexpr float kInside = 0.012f;
        const bool hangsAtTheBack = ofGame && ofGame->point.z < middle.z;
        const float furthest = std::abs(outerSide) - kInside;
        const float side = ofGame ? std::min(std::abs(ofGame->point.x), furthest) : furthest - 0.02f;
        return {{-inwards * side, middle.y, hangsAtTheBack ? box.low.z + kInside : box.high.z - kInside}, isLeft(part) != hangsAtTheBack ? kUp : kDown};
    }
    case kMirror: // folds back, towards the side window
        return {{(isLeft(part) ? box.high.x : box.low.x) - kEdge * inwards, middle.y, middle.z}, isLeft(part) ? kDown : kUp};
    case kPaddle: {
        // It hangs on an arm that comes from the hub, so the driver pulls all of it to him, and its outer edge the furthest.
        constexpr float kArm = 0.05f;
        const float lean = wheelTilt * kRadians;
        const Vec3 up{0, std::cos(lean), std::sin(lean)};
        return {{(isLeft(part) ? box.high.x : box.low.x) + kArm * inwards, middle.y, middle.z}, isLeft(part) ? up * -1.0f : up};
    }
    case kBonnet:
        return ofGame.value_or(Line{{0, box.high.y - 0.03f, box.low.z + kEdge}, {-1, 0, 0}});
    case kBoot:
        return ofGame.value_or(Line{{0, box.high.y - 0.03f, box.high.z - kEdge}, {1, 0, 0}});
    default:
        return ofGame.value_or(Line{middle, kUp});
    }
}

Vec3 usualPoint(PartName part, const Box& box, const Line& hinge, bool fromInside)
{
    // Measured on the 3D models of all 80 cars: there the surface is this far from the box, give or take a few centimetres.
    const Vec3 middle = box.middle(), size = box.size();
    const bool hangsInFront = hinge.point.z > middle.z;
    switch (part.kind) {
    case kDoor: {
        if (fromInside) // below the window, where one finds it from the seat
            return {isLeft(part) ? box.high.x - 0.075f : box.low.x + 0.075f, box.low.y + 0.65f * std::min(size.y, 0.8f), box.low.z + 0.6f * size.z};
        const float side = isLeft(part) ? box.low.x + 0.025f : box.high.x - 0.025f;
        return {side, box.low.y + 0.45f * size.y, hangsInFront ? box.low.z + 0.2f * size.z : box.high.z - 0.2f * size.z};
    }
    case kBonnet:
        if (hangsInFront) // as in a Corvette
            return {middle.x, box.high.y - 0.1f * size.y, box.low.z + 0.12f * size.z};
        return {middle.x, box.low.y + 0.45f * size.y, box.high.z - 0.15f * size.z};
    case kBoot:
        if (hinge.direction.x < 0) // opens to the back: a tailgate
            return {middle.x, box.high.y - 0.1f * size.y, box.high.z - 0.1f * size.z};
        return {middle.x, box.low.y + 0.3f * size.y, box.low.z + 0.05f};
    default:
        return middle;
    }
}

Box cabinFrom(const Box& door, float top)
{
    // A little smaller than it is, so that nothing on its outside counts as behind it.
    const float half = std::max(std::max(std::abs(door.low.x), std::abs(door.high.x)) - 0.3f, 0.2f);
    const float bottom = door.low.y + 0.6f * std::min(door.size().y, 0.8f);
    return {{-half, bottom, door.low.z - 0.35f}, {half, std::max(top - 0.03f, bottom + 0.1f), door.high.z - 0.15f}};
}

bool crossesPanel(const Vec3& eye, const Vec3& target, const Box& bounds)
{
    const Vec3 way = target - eye;
    const float metres = length(way);
    // A target or eye can sit a little inside its trim. Do not count either endpoint as an obstruction.
    constexpr float kSurface = 0.035f;
    if (metres <= 2 * kSurface || bounds.high.x < bounds.low.x || bounds.high.y < bounds.low.y || bounds.high.z < bounds.low.z)
        return false;
    float enter = kSurface / metres, leave = 1 - enter;
    const auto slab = [&](float from, float along, float low, float high) {
        if (std::abs(along) < 1e-6f)
            return from > low && from < high;
        const float one = (low - from) / along, other = (high - from) / along;
        enter = std::max(enter, std::min(one, other));
        leave = std::min(leave, std::max(one, other));
        return enter <= leave;
    };
    return slab(eye.x, way.x, bounds.low.x, bounds.high.x) && slab(eye.y, way.y, bounds.low.y, bounds.high.y)
        && slab(eye.z, way.z, bounds.low.z, bounds.high.z);
}

bool onFarSide(PartName part, const Vec3& point, const Vec3& camera)
{
    if (part.kind != kDoor && part.kind != kWindow && part.kind != kMirror)
        return false;
    // Use the actual part side, not its handle's x: a control can sit on the centre console.
    const bool right = part.place == kRight || part.place == kFrontRight || part.place == kBackRight;
    constexpr float kCentre = 0.12f;
    if (isLeft(part) || (!right && point.x < -kCentre))
        return camera.x > kCentre;
    return (right || point.x > kCentre) && camera.x < -kCentre;
}

bool isHidden(PartName part, const Vec3& point, const Vec3& camera, const Box& cabin)
{
    if (onFarSide(part, point, camera))
        return true;
    if (part.kind == kDoor || part.kind == kMirror || part.kind == kWindow) {
        const Vec3 way = camera - point;
        const float outwards = point.x < 0 ? -way.x : way.x;
        if (outwards + 0.15f * way.y < 0.02f * length(way))
            return true;
    }
    if (part.kind == kBonnet || part.kind == kBoot) {
        const Vec3 centre = cabin.middle(), view = camera - centre;
        const float farEnd = point.z < centre.z ? view.z : -view.z;
        // A low rear or chase view shouldn't offer the front lid, even if the sight line grazes above the cabin box.
        // Determine the end from the model, not from the engine layout. A view from the side or above can still see it.
        if (farEnd > std::max({0.5f * cabin.size().z, std::abs(view.x), view.y}))
            return true;
    }
    return crossesPanel(camera, point, cabin);
}

bool isAtTheSide(PartName part) { return (part.place >= kFrontLeft && part.place <= kBackRight) || part.place == kLeft || part.place == kRight; }

bool isInTheCabin(PartName part) { return !isOwn(part) && std::ranges::find(kInTheCabin, part.kind) != std::end(kInTheCabin); }

bool isInReachFromInside(PartName part) { return isInTheCabin(part) || part.kind == kDoor || part.kind == kMirror || part.kind == kWindow; }

Frame Way::moved(const Frame& shut, float amount) const
{
    Frame frame = shut;
    if (hinge && degrees != 0)
        frame = frame.turnedAround(hinge->point, normalized(hinge->direction, {0, 1, 0}), degrees * kRadians * amount);
    frame.place = frame.place + slide * amount;
    return frame;
}

Way wayIntoTheDoor(PartName window, const Box& box)
{
    // Tried with the 3D models of 35 cars: this hides 95 of 100 parts of the glass from the seats and from outside. Straight down it was half of them.
    constexpr float kUpright = 1.05f; // a little further than upright: doors get wider below the window
    constexpr float kLeast = 0.02f;   // radians
    const Vec3 middle = box.middle(), size = box.size();
    const float tall = std::hypot(size.x, size.y), lean = kUpright * std::atan2(size.x, size.y), outwards = isLeft(window) ? -1.0f : 1.0f;
    if (lean < kLeast)
        return {std::nullopt, 0, {0, -tall, 0}};
    const float radius = tall / lean; // on this circle the turn takes it down by its own height
    return {Line{{middle.x - outwards * radius * std::cos(lean), middle.y - radius * std::sin(lean), middle.z}, {0, 0, -outwards}}, lean / kRadians, {}};
}

void Motion::moveTo(float aim)
{
    m_aim = std::clamp(aim, 0.0f, 1.0f);
    m_atRest = m_atRest && m_aim == m_amount;
}

void Motion::update(float seconds, float duration, Drive drive)
{
    constexpr float kStep = 1.0f / 240; // so that it doesn't matter how many pictures per second there are
    duration = std::max(duration, 0.05f);
    for (float left = std::min(seconds, 0.25f); left > 0 && !m_atRest; left -= kStep)
        step(std::min(left, kStep), duration, drive);
}

void Motion::step(float seconds, float duration, Drive drive)
{
    const float way = m_aim - m_amount;
    if (drive == Drive::Motor) {
        m_speed = way < 0 ? -1 / duration : 1 / duration;
        m_atRest = std::abs(way) <= seconds / duration;
        m_amount = m_atRest ? m_aim : m_amount + m_speed * seconds;
        return;
    }
    if (m_aim == 0) { // it falls, faster and faster, and springs back a little
        constexpr float kBounce = 0.12f, kGentle = 0.35f;
        m_speed -= 2.4f / (duration * duration) * seconds;
        m_amount += m_speed * seconds;
        if (m_amount <= 0) {
            m_atRest = -m_speed * duration < kGentle;
            m_speed = m_atRest ? 0 : -m_speed * kBounce;
            m_amount = 0;
        }
        return;
    }
    // A weight on a spring, with enough friction to swing over only once.
    constexpr float kFriction = 0.8f, kStill = 0.0005f;
    const float stiffness = 5 / duration;
    m_speed += (stiffness * stiffness * way - 2 * kFriction * stiffness * m_speed) * seconds;
    m_amount = std::max(m_amount + m_speed * seconds, 0.0f);
    if (std::abs(m_aim - m_amount) < kStill && std::abs(m_speed) < kStill * stiffness) {
        m_amount = m_aim;
        m_speed = 0;
        m_atRest = true;
    }
}

} // namespace triggers
