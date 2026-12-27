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
    std::byte unknown12C[0x58];
};
static_assert(sizeof(Part) == 0x184 && offsetof(Part, seat) == 0x30 && offsetof(Part, parent) == 0x9C);
static_assert(offsetof(Part, isLoose) == 0xBC && offsetof(Part, element) == 0xF8 && offsetof(Part, hingeCount) == 0x128);

inline constexpr int kPlaces = 16; ///< left, right, front... see Parts.cpp
inline constexpr int kKinds = 37;  ///< door, bonnet, mirror...

struct PartsOfKind {
    Part places[kPlaces];
    std::byte unknown1840[4];
};
static_assert(sizeof(PartsOfKind) == 0x1844);

/// What is drawn of a car.
struct DrawnCar {
    std::byte unknown000[0x50];
    Frame frame;               // 050
    std::byte unknown080[0x128];
    PartsOfKind parts[kKinds]; // 1A8
};
static_assert(offsetof(DrawnCar, frame) == 0x50 && offsetof(DrawnCar, parts) == 0x1A8);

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
    std::byte unknown054[0x224];
    const char* picture; // 278  in the menus: Dodge_ViperACR_Stock. The special cars have that of the usual one
};
static_assert(offsetof(CarRecord, name) == 0x10 && offsetof(CarRecord, hinges) == 0x4C && offsetof(CarRecord, picture) == 0x278);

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

/// The part is shut and fastened again, also after a crash.
inline void fasten(Part& part) { reinterpret_cast<void(__thiscall*)(Part*)>(address::kFasten)(&part); }

} // namespace blur
