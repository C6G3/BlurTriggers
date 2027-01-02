#pragma once
// What a car and its parts look like in the game's memory: only what the plugin needs. The comments say where each thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>

namespace blur {

using triggers::Frame;
using triggers::Vec3;

/// A part as the 3D model has it.
struct Element {
    Frame seat;     // 00  where its zero point is in the car
    Vec3 low, high; // 30  the box around it, seen from there
};
static_assert(offsetof(Element, low) == 0x30 && offsetof(Element, high) == 0x3C);

/// A part of a car that is being drawn. From its seat, the game works out for every picture where the part is, and what
/// hangs on it comes along: a mirror and its lamp on a door, for example.
struct Part {
    Frame shown;            // 000  in the world
    Frame seat;             // 030  in the car, or in the part it hangs on
    std::byte unknown060[0x3C];
    const Part* parent;     // 09C  the part it hangs on, or null
    std::byte unknown0A0[0x1C];
    bool isLoose;           // 0BC  a crash has loosened it: the game's physics move it now
    bool isGone;            // 0BD  it has come off
    std::byte unknown0BE[0x3A];
    const Element* element; // 0F8  null: the car hasn't got this part
    std::byte unknown0FC[0x2C];
    int hingeCount;         // 128  how many hinges the game's physics have for it
    std::byte unknown12C[0x21];
    std::uint8_t isShown;   // 14D  0: never, 1: always, kAsTheModelSays
    std::byte unknown14E[0x36];

    static constexpr std::uint8_t kAsTheModelSays = 0xFF; ///< what it is for all parts at first
};
static_assert(sizeof(Part) == 0x184 && offsetof(Part, seat) == 0x30 && offsetof(Part, parent) == 0x9C);
static_assert(offsetof(Part, isLoose) == 0xBC && offsetof(Part, element) == 0xF8 && offsetof(Part, hingeCount) == 0x128 && offsetof(Part, isShown) == 0x14D);

inline constexpr int kPlaces = 16; ///< left, right, front... see Parts.cpp
inline constexpr int kKinds = 37;  ///< door, bonnet, mirror...

struct PartsOfKind {
    Part places[kPlaces];
    std::byte unknown1840[4];
};
static_assert(sizeof(PartsOfKind) == 0x1844);

/// What is drawn of a car. The game fills in the numbers whenever its physics have moved the car (0x0044A630).
struct DrawnCar {
    std::byte unknown000[0x50];
    Frame frame;               // 050
    std::byte unknown080[0x18];
    Vec3 velocity;             // 098  metres per second, in the world
    std::byte unknown0A4[0x24];
    std::int8_t gear;          // 0C8  -1 is reverse
    std::byte unknown0C9[3];
    float revs;                // 0CC  per minute
    float revLimit;            // 0D0
    float throttle;            // 0D4  0 to 1
    float brake;               // 0D8
    float milesPerHour;        // 0DC
    float speed;               // 0E0  metres per second
    float steering;            // 0E4
    bool isHandbrakeOn;        // 0E8
    std::byte unknown0E9[3];
    bool hasLowBeam;           // 0EC
    std::byte unknown0ED[3];
    bool hasTailLights;        // 0F0
    std::byte unknown0F1;
    bool hasHighBeam;          // 0F2
    bool isOnTheGround;        // 0F3  with all wheels
    std::byte unknown0F4[0xB4];
    PartsOfKind parts[kKinds]; // 1A8
};
static_assert(offsetof(DrawnCar, frame) == 0x50 && offsetof(DrawnCar, velocity) == 0x98 && offsetof(DrawnCar, gear) == 0xC8);
static_assert(offsetof(DrawnCar, steering) == 0xE4 && offsetof(DrawnCar, isOnTheGround) == 0xF3 && offsetof(DrawnCar, parts) == 0x1A8);

/// A car on the track.
struct Vehicle {
    std::byte unknown000[0x228];
    DrawnCar* drawn;      // 228
    std::byte unknown22C[0xA4];
    std::uint32_t number; // 2D0  which car it is
};
static_assert(offsetof(Vehicle, drawn) == 0x228 && offsetof(Vehicle, number) == 0x2D0);

/// How a record of the game's data points to another one.
struct Reference {
    struct Block {
        std::int16_t number;
        std::byte unknown2[6];
        std::uintptr_t memory; // 8
    };
    const Block* block;
    std::int16_t number;
    std::uint16_t offset;

    template <class Record>
    const Record* get() const
    {
        const bool there = block != nullptr && block->number == number && block->memory != 0;
        return there ? reinterpret_cast<const Record*>(block->memory + offset) : nullptr;
    }
};
static_assert(sizeof(Reference) == 8);

struct PartNumbers {
    int kind, place;
};

/// Where a part swings when a crash has loosened it.
struct Hinge {
    std::byte unknown00[4];
    int type;       // 04  3: around a line
    Reference part; // 08  PartNumbers
    Vec3 position;  // 10  a point of the line, in the car
    Vec3 axis;      // 1C  its direction
    float low;      // 28  degrees
    float high;     // 2C
};
static_assert(offsetof(Hinge, position) == 0x10 && offsetof(Hinge, high) == 0x2C);
inline constexpr int kSwings = 3;

struct Hinges {
    const Hinge* const* list;
    int count;
};

/// What the game knows about a car ("AmaxVehicle").
struct CarRecord {
    std::byte unknown000[0x10];
    const char* name;    // 010  of its 3D model: Dodge_ViperACR_Legend_III
    std::byte unknown014[0x38];
    Reference hinges;    // 04C
    std::byte unknown054[0x15C];
    Vec3 driver;         // 1B0  where the driver's figure stands in the car
    Vec3 steeringWheel;  // 1BC  the middle of the steering wheel, seen from there
    float wheelTilt;     // 1C8  how far it leans to the front, in degrees. 0: it stands upright
    std::byte unknown1CC[0xAC];
    const char* picture; // 278  in the menus: Dodge_ViperACR_Stock. The special cars have that of the usual one
};
static_assert(offsetof(CarRecord, name) == 0x10 && offsetof(CarRecord, hinges) == 0x4C && offsetof(CarRecord, picture) == 0x278);
static_assert(offsetof(CarRecord, driver) == 0x1B0 && offsetof(CarRecord, wheelTilt) == 0x1C8);

/// The figure that sits in a car. It moves its hands on the steering wheel by itself; the wheel the makers have left as it is.
struct Driver {
    std::byte unknown000[0x20];
    Reference record; // 020  CarRecord: of the car it was made for
    std::byte unknown028[0xD10];
    const Frame* car; // D38  the place of the car it sits in, or null
    std::byte unknownD3C[0x54];
    float turned;     // D90  how far its hands have turned the wheel, to the right, in radians
};
static_assert(offsetof(Driver, record) == 0x20 && offsetof(Driver, car) == 0xD38 && offsetof(Driver, turned) == 0xD90);

/// The one in this car, or null.
inline const Driver* driverOf(const DrawnCar& car)
{
    struct Drivers {
        std::byte unknown00[0x10];
        const Driver* const* list; // 10  with holes
        std::byte unknown14[4];
        std::uint32_t count;       // 18
    };
    static_assert(offsetof(Drivers, count) == 0x18);
    constexpr std::uint32_t kMost = 64;
    const auto* drivers = *reinterpret_cast<const Drivers* const*>(address::kDrivers);
    for (std::uint32_t i = 0; drivers != nullptr && drivers->list != nullptr && i < std::min(drivers->count, kMost); ++i)
        if (const Driver* driver = drivers->list[i]; driver != nullptr && driver->car == &car.frame)
            return driver;
    return nullptr;
}

/// How fast time goes for the cars. The cameras get real seconds.
inline float speedOfTime()
{
    const auto game = *reinterpret_cast<const std::uintptr_t*>(address::kClock);
    const float speed = game != 0 ? *reinterpret_cast<const float*>(game + address::kSpeedInClock) : 1;
    return speed > 0 && speed <= 10 ? speed : 1;
}

inline const Vehicle* vehicleOf(std::uint32_t handle)
{
    return reinterpret_cast<const Vehicle*(__cdecl*)(const std::uint32_t*)>(address::kVehicle)(&handle);
}

/// The cars of a race.
struct Race {
    struct Entry {
        std::uint32_t vehicle; ///< the number behind which it is
        std::byte unknown04[12];
    };
    struct Seat {
        std::int8_t car, controller;
    };

    std::byte unknown000[0x64];
    Entry cars[19];  // 064  there can be one more
    std::byte unknown194[0xC];
    int count;       // 1A0
    std::byte unknown1A4[0x148];
    Seat players[4]; // 2EC  which car each player on this PC has
    int playerCount; // 2F4
};
static_assert(offsetof(Race, count) == 0x1A0 && offsetof(Race, players) == 0x2EC && offsetof(Race, playerCount) == 0x2F4);

/// The race that is going on, or null.
inline const Race* race()
{
    const std::byte* at = *reinterpret_cast<const std::byte* const*>(address::kClock);
    for (const std::uintptr_t offset : {0xC90, 0x30, 0xA10}) // the scene, the world in it, and the race there
        at = at != nullptr ? *reinterpret_cast<const std::byte* const*>(at + offset) : nullptr;
    return reinterpret_cast<const Race*>(at);
}

/// Its cars, in the same order as in the grid (Network.hpp).
inline std::span<const Race::Entry> carsOf(const Race* race)
{
    const int count = race != nullptr ? std::clamp(race->count, 0, static_cast<int>(std::size(race->cars))) : 0;
    return count > 0 ? std::span<const Race::Entry>(race->cars).first(static_cast<std::size_t>(count)) : std::span<const Race::Entry>();
}

/// The number behind which the first player's own car is, whichever one he sits in. 0: there is none.
inline std::uint32_t ownVehicle()
{
    const Race* now = race();
    const std::span<const Race::Entry> cars = carsOf(now);
    const int car = now != nullptr && now->playerCount > 0 ? now->players[0].car : -1;
    return car >= 0 && car < static_cast<int>(cars.size()) ? cars[static_cast<std::size_t>(car)].vehicle : 0;
}

inline const CarRecord* recordOf(std::uint32_t number)
{
    return reinterpret_cast<const CarRecord*(__thiscall*)(std::uintptr_t, std::uint32_t)>(address::kFindCar)(address::kCarList, number);
}

/// From now on the game's physics move the part, between two angles (radians).
inline void letSwing(Part& part, float low, float high)
{
    reinterpret_cast<void(__thiscall*)(Part*, float, float)>(address::kLetSwing)(&part, low, high);
}

/// The game draws the part from now on.
inline void show(Part& part)
{
    part.isShown = Part::kAsTheModelSays;
    reinterpret_cast<void(__thiscall*)(Part*, bool, int)>(address::kShowPart)(&part, true, 0);
}

/// The part is shut and fastened again, also after a crash.
inline void fasten(Part& part) { reinterpret_cast<void(__thiscall*)(Part*)>(address::kFasten)(&part); }

} // namespace blur
