#pragma once
// Doors that several players open, in a race with others: what one of them moves is told to the PCs of all others, and moves there as well. It
// goes through the game's own connection between them, which is the same in their own network and online; but online nothing is told, see
// kTellsOnline in Game.cpp. Whoever doesn't have the plugin doesn't notice anything of it.

#include "Triggers.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace triggers {

/// Somebody has moved a part of a car.
struct Moving {
    std::uint8_t car = 0; ///< its number in the race, the same on every PC
    PartName part;
    Opening how;          ///< with the way it goes, also when that hasn't changed
    float amount = 0;     ///< 0: shut, 1: open
    std::string clip;     ///< not a part, but this clip of the car is played up to there
};

class Together {
public:
    static constexpr std::uint8_t kKind = 0xC7; ///< of these messages, among those of the game

    /// Sends this to all others.
    using Send = std::function<void(std::span<const std::byte> message)>;

    /// This player has moved something. `own` is his number in the race.
    void tell(std::uint8_t own, const Moving& moving);
    /// Once per picture: says it, and some more times, because a message may get lost.
    void step(float seconds, const Send& send);
    /// A message of another player: what has to move here, too. Nothing: somebody has moved the same part later, or the message makes no sense.
    std::optional<Moving> hear(std::uint8_t sender, std::span<const std::byte> message);
    /// The race is over.
    void forget();

private:
    struct Key {
        std::uint8_t car;
        int kind, place;
        std::string clip;
        friend auto operator<=>(const Key&, const Key&) = default;
    };
    /// Which movement of a part it is. When two players move it at the same time, the one with the higher number counts, on every PC.
    struct Turn {
        std::uint16_t count = 0;
        std::uint8_t player = 0;
        friend auto operator<=>(const Turn&, const Turn&) = default;
    };
    struct Told {
        Moving moving;
        std::uint16_t count;
        int times = 0;       ///< it has been said so often
        float untilNext = 0; ///< seconds
    };

    static Key keyOf(const Moving& moving) { return {moving.car, moving.part.kind, moving.part.place, moving.clip}; }
    static std::vector<std::byte> write(const Told& told);

    std::map<Key, Turn> m_turns; ///< the last movement of every part
    std::map<Key, Told> m_told;  ///< those of this player that are still being said
};

} // namespace triggers
