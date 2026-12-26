#pragma once
// What the game's cameras look like in its memory: only what the plugin needs. The comments say where each thing is.

#include "Math.hpp"

#include <cstddef>
#include <cstdint>

namespace blur {

using triggers::Quaternion;
using triggers::Vec3;

/// Every camera of the game begins like this.
struct Camera {
    std::byte unknown00[0x2C];
    Vec3 position;     // 2C
    std::byte unknown38[0x10];
    Quaternion turn;   // 48  what the picture shows
    float fieldOfView; // 58  radians, from the lower edge of the picture to the upper one
};
static_assert(offsetof(Camera, position) == 0x2C && offsetof(Camera, turn) == 0x48 && offsetof(Camera, fieldOfView) == 0x58);

/// The cameras of one player on his car. The game calls it "VehicleFeed".
struct Feed {
    std::byte unknown00[0x2C];
    std::uint32_t vehicle; // 2C  the number behind which the car is
    const Camera* shown;   // 30  what comes out
    std::byte unknown34[0x5C];
    bool mayChange;        // 90  false while the game shows a scene of its own, such as a wreck
    bool isShown;          // 91  false in the photo mode
};
static_assert(offsetof(Feed, vehicle) == 0x2C && offsetof(Feed, shown) == 0x30 && offsetof(Feed, mayChange) == 0x90);

struct Player {
    std::byte unknown00[8];
    const Feed* feed; // 08
    std::byte unknown0C[0x10];
};
static_assert(sizeof(Player) == 0x1C);

struct Cameras {
    std::byte unknown00[0x1C];
    const Player* players; // 1C
    std::byte unknown20[4];
    int playerCount;       // 24
};
static_assert(offsetof(Cameras, playerCount) == 0x24);

} // namespace blur
