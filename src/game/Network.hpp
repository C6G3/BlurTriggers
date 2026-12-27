#pragma once
// A race over a network, the players' own one or online: who is there, and how the game sends them something. Only what the plugin needs. The
// comments say where each thing is.

#include "game/Addresses.hpp"
#include "game/Cars.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace blur {

/// The grid of a race. On every PC its cars stand there in another order, so for the others a car is its number.
struct Grid {
    struct Entry {
        int driver;             // 000  who drives it here: Drives
        std::byte unknown004[0x41F];
        std::uint8_t number;    // 423  that of its player, or one of its own
        std::uint8_t mover;     // 424  a computer's car: the player on whose PC it moves. They share these cars. 0: it is a player's own
        std::byte unknown425[0x11B];
    };
    static_assert(sizeof(Entry) == 0x540);

    std::byte unknown000[0x298];
    std::uint32_t count; // 298
    std::byte unknown29C[4];
    Entry cars[20];      // 2A0
};
static_assert(offsetof(Grid, count) == 0x298 && offsetof(Grid, cars) == 0x2A0 && offsetof(Grid::Entry, number) == 0x423 && offsetof(Grid::Entry, mover) == 0x424);

inline const Grid* grid()
{
    constexpr std::size_t kGridInRules = 8;
    const auto* rules = *reinterpret_cast<const std::byte* const*>(address::kRules);
    return rules != nullptr ? reinterpret_cast<const Grid*>(rules + kGridInRules) : nullptr;
}

/// The number of a car in a race with others, the same on every PC, and the other way round. 0: there is none.
inline std::uint8_t numberOf(std::uint32_t vehicle)
{
    const Grid* all = grid();
    const std::span<const Race::Entry> cars = carsOf(race());
    for (std::size_t place = 0; all != nullptr && place < std::min<std::size_t>(cars.size(), all->count); ++place)
        if (cars[place].vehicle == vehicle)
            return all->cars[place].number;
    return 0;
}
inline std::uint32_t vehicleWith(std::uint8_t number)
{
    const Grid* all = grid();
    const std::span<const Race::Entry> cars = carsOf(race());
    for (std::size_t place = 0; all != nullptr && place < std::min<std::size_t>(cars.size(), all->count); ++place)
        if (all->cars[place].number == number)
            return cars[place].vehicle;
    return 0;
}

/// Somebody in the session.
struct NetPlayer {
    std::byte unknown000[4];
    NetPlayer* next;         // 004
    std::byte unknown008[0x38];
    bool isSecond;           // 040  he plays on the same PC as another one of the list
    std::uint8_t controller; // 041  which one he plays with. kAway: he is on another PC
    std::byte unknown042[0x16];
    char16_t name[17];       // 058
    std::byte unknown07A[0x6E];
    int state;               // 0E8  0: he has gone
    std::byte unknown0EC[0x30];
    std::uint8_t number;     // 11C  the same on every PC

    static constexpr std::uint8_t kAway = 0xFF;
    bool isElsewhere() const { return controller == kAway && state != 0; }
};
static_assert(offsetof(NetPlayer, controller) == 0x41 && offsetof(NetPlayer, name) == 0x58 && offsetof(NetPlayer, state) == 0xE8 && offsetof(NetPlayer, number) == 0x11C);

struct NetSession {
    std::byte unknown00[8];
    bool isValid;       // 08
    std::byte unknown09[0xF];
    NetPlayer* players; // 18
};
static_assert(offsetof(NetSession, players) == 0x18);

/// The race's half of the network. That of a party begins in the same way.
struct NetRace {
    std::byte unknown000[0x410];
    bool isRunning;   // 410
    bool isOnline;    // 411  through servers, and not in the players' own network
    bool isInSession; // 412
};
static_assert(offsetof(NetRace, isRunning) == 0x410 && offsetof(NetRace, isOnline) == 0x411 && offsetof(NetRace, isInSession) == 0x412);

/// The players have met through servers: for a race, or as a party before it.
inline bool isOnline()
{
    const auto* race = *reinterpret_cast<const NetRace* const*>(address::kNetRace);
    const auto* party = *reinterpret_cast<const NetRace* const*>(address::kNetParty);
    const bool isRace = race != nullptr && race->isInSession && race->isOnline;
    return *reinterpret_cast<const bool*>(address::kNetRunning) && (isRace || (party != nullptr && party->isOnline));
}

/// The session of this race, or null when nobody else is there.
inline const NetSession* netSession()
{
    const auto* race = *reinterpret_cast<const NetRace* const*>(address::kNetRace);
    const auto* session = *reinterpret_cast<const NetSession* const*>(address::kNetSession);
    const bool isGoing = *reinterpret_cast<const bool*>(address::kNetRunning) && race != nullptr && race->isRunning && race->isInSession;
    return isGoing && session != nullptr && session->isValid ? session : nullptr;
}

template <class Callable>
void forEachPlayer(const NetSession& session, Callable&& callable)
{
    constexpr int kMost = 64; // the list is never that long
    int count = 0;
    for (NetPlayer* player = session.players; player != nullptr && count < kMost; player = player->next, ++count)
        callable(*player);
}

/// The number of the player who sits here, or 0.
inline std::uint8_t ownNumber(const NetSession& session)
{
    std::uint8_t number = 0;
    forEachPlayer(session, [&number](const NetPlayer& player) {
        if (number == 0 && player.controller != NetPlayer::kAway && !player.isSecond)
            number = player.number;
    });
    return number;
}

/// Something that goes to another PC once, and may get lost.
struct NetMessage {
    const void* functions;    // 00
    bool isReady;             // 04
    bool isKept;              // 05  it isn't one of these: the game sends it again until it has arrived
    bool hasHead;             // 06
    bool isComplete;          // 07
    std::byte* bytes;         // 08  how many follow, less 2; the sender's number and 2 bits; its kind. Then what it says
    std::uint16_t room, size; // 0C
    std::uint16_t read;       // 10
    int state;                // 14  0: nobody reads or writes it
};
static_assert(sizeof(NetMessage) == 0x18 && offsetof(NetMessage, bytes) == 0x08 && offsetof(NetMessage, size) == 0x0E && offsetof(NetMessage, state) == 0x14);

inline constexpr std::size_t kNetHead = 4, kNetMost = 0x200; ///< bytes

/// What it says, without its head.
inline std::span<const std::byte> contentOf(const NetMessage& message)
{
    const bool isPlain = message.isReady && !message.isKept && message.hasHead && message.bytes != nullptr && message.size >= kNetHead;
    return isPlain ? std::span<const std::byte>(message.bytes + kNetHead, message.size - kNetHead) : std::span<const std::byte>();
}

/// Sends something to a player the way the game sends him how its cars move. False: he isn't connected.
inline bool send(NetPlayer& player, std::uint8_t kind, std::uint8_t sender, std::span<const std::byte> content)
{
    std::array<std::byte, kNetHead + kNetMost> bytes;
    void* const network = *reinterpret_cast<void* const*>(address::kNetwork);
    if (network == nullptr || content.size() > kNetMost)
        return false;
    const auto size = static_cast<std::uint16_t>(kNetHead + content.size()), follow = static_cast<std::uint16_t>(size - 2);
    std::memcpy(bytes.data(), &follow, sizeof(follow));
    bytes[2] = static_cast<std::byte>((sender & 0x3F) << 2);
    bytes[3] = static_cast<std::byte>(kind);
    std::memcpy(bytes.data() + kNetHead, content.data(), content.size());
    const NetMessage message{nullptr, true, false, true, true, bytes.data(), static_cast<std::uint16_t>(bytes.size()), size, 0, 0};
    constexpr bool kOfTheParty = false;
    return reinterpret_cast<bool(__thiscall*)(NetPlayer*, const NetMessage*, bool, void*)>(address::kSendOnce)(&player, &message, kOfTheParty, network);
}

} // namespace blur
