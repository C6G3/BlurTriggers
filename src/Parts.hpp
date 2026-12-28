#pragma once
// The parts of a car that can be opened: their names, the line they turn around, where one would take hold of them, and how
// they move. Everything here is worked out from numbers; Game.cpp puts it into the running game.

#include "Math.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace triggers {

/// "Door Left": what it is, and which of them. The numbers are the game's own.
struct PartName {
    int kind = 0, place = 0;

    friend bool operator==(const PartName&, const PartName&) = default;
};

/// The kinds of parts that the plugin treats in their own way.
enum Kind : int { kBonnet = 9, kBoot = 10, kDoor = 11, kMirror = 14, kPaddle = 20, kWindow = 22 };

/// Reads "Door Left", and "e_door_left" as it is called in the 3D models. Upper and lower case are the same.
std::optional<PartName> partNamed(std::string_view text);
std::string nameOf(PartName part);

/// Parts can have names the game doesn't know, "Engine Block". They sit where the game would have a fourth gear lever: from this place on.
inline constexpr int kFirstOwnPlace = 7;
/// ... and are called so from now on.
void callIt(PartName part, std::string_view name);

/// The names a part can have in different cars, the likely one first: some say "front left" where others say "left".
std::vector<PartName> otherNames(PartName part);

/// The box around a part, in the car.
struct Box {
    Vec3 low, high;

    Vec3 middle() const { return (low + high) * 0.5f; }
    Vec3 size() const { return high - low; }
};

/// The line a part turns around. Turned by more than 0 it opens.
struct Line {
    Vec3 point, direction;
};

/// Where a part turns in most cars, from the box around it. `ofGame` is the hinge the game has for it, if there is one. For
/// lids it is right. Doors only rattle there after a crash, so nobody noticed that they hang askew, and in some cars not at
/// the edge of the door, but up to 20 cm beside it.
Line usualHinge(PartName part, const Box& box, const std::optional<Line>& ofGame);

/// Where one takes hold of a part: a door at its handle, a lid at the edge that comes up. A door has a handle inside, too.
Vec3 usualPoint(PartName part, const Box& box, const Line& hinge, bool fromInside = false);

/// The cabin, which hides what is behind it: from a door, and how high the windows are.
Box cabinFrom(const Box& door, float top);

/// Does the sight line cross solid bounds before arriving at the target? All positions are in the same frame.
bool crossesPanel(const Vec3& eye, const Vec3& target, const Box& bounds);

/// Closed side handles only belong to the side of the car the viewer is on. A centred interior camera can use either side.
bool onFarSide(PartName part, const Vec3& point, const Vec3& camera);

/// Whether the car is between an exterior camera and a shut part. All positions are in the car.
bool isHidden(PartName part, const Vec3& point, const Vec3& camera, const Box& cabin);

/// Steering wheel, handbrake and so on.
bool isInTheCabin(PartName part);

/// Whether one can reach a part from the seats while it is shut. A bonnet, for example, one can't.
bool isInReachFromInside(PartName part);

/// What a part does on its way from shut to open.
struct Way {
    std::optional<Line> hinge; ///< it turns around this, by so many degrees
    float degrees = 0;
    Vec3 slide;                ///< it goes this far

    /// Where a part sits that is open by `amount`: 0 is shut, 1 as far as it goes.
    Frame moved(const Frame& shut, float amount) const;
    Vec3 moved(const Vec3& shut, float amount) const { return moved({{}, shut}, amount).place; }
};

/// Takes a part from shut to open and back.
class Motion {
public:
    enum class Drive {
        Push,  ///< a hand: it swings open, a little too far, and falls shut
        Motor, ///< always the same speed
    };

    float amount() const { return m_amount; }
    float aim() const { return m_aim; }
    bool isAtRest() const { return m_atRest; }

    void moveTo(float aim);
    /// `duration`: seconds for the whole way.
    void update(float seconds, float duration, Drive drive = Drive::Push);

private:
    void step(float seconds, float duration, Drive drive);

    float m_amount = 0, m_speed = 0, m_aim = 0;
    bool m_atRest = true;
};

} // namespace triggers
