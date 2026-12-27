#pragma once
// One car on the track, as long as it is there: which triggers it has and where, and what of it is open. It keeps that also while nobody can
// use its triggers.

#include "Settings.hpp"
#include "Sounds.hpp"
#include "Triggers.hpp"
#include "game/Cars.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace triggers {

class Car {
public:
    /// `handle` is the number behind which the game has it: blur::vehicleOf(). `files` are its own from now on.
    Car(std::uint32_t handle, const blur::Vehicle& vehicle, const blur::CarRecord* record, const Files& files);
    Car(const Car&) = delete;
    Car& operator=(const Car&) = delete;

    std::uint32_t handle() const { return m_handle; }
    std::uint32_t number() const { return m_number; } ///< which car it is
    const blur::DrawnCar& drawn() const { return *m_drawn; }
    const Settings& settings() const { return m_settings; }
    /// Whether this is what the game has behind that number now, or null.
    bool is(const blur::Vehicle* vehicle) const { return vehicle != nullptr && vehicle->drawn == m_drawn && vehicle->number == m_number; }

    /// Reads which triggers it has, and where. What is open stays open.
    void readSettings(Sounds& sounds);
    bool hasNewSettings() const { return m_files.hasChanged(); }

    /// A part of it that can be moved.
    struct Moved {
        blur::Part* part = nullptr;
        PartName name;
        Line hinge; ///< in the car
    };
    /// Nothing when it hasn't got this part.
    std::optional<Moved> partOf(PartName name) const;

    struct Active {
        const Trigger* trigger = nullptr;
        std::optional<Moved> on; ///< the part it sits on, if there is one
        Vec3 point;              ///< in the car, while everything is shut
        Vec3 pointInside;        ///< the same for someone who sits in there
        bool isOn = false;       ///< for one that opens nothing: used an odd number of times
        float shown = 0, pressed = 0, dot = 0;
        bool toTheLeft = false;

        /// A script can do anything, but on a door it most likely opens that door.
        bool opensPart() const { return on && !isInTheCabin(on->name); }
    };
    std::vector<Active>& triggers() { return m_active; }
    bool isOpen(const Active& active) const { return active.opensPart() ? positionOf(*active.on->part).aim > 0.5f : active.isOn; }

    /// Where its triggers are in this picture, one for each. Nobody can use them while the car sleeps.
    void addHandles(const Picture& picture, bool isAwake, std::vector<Handle>& handles) const;

    /// How far a part is open, and where it is going: 0 to 1.
    struct Position {
        float amount = 0, aim = 0;
    };
    Position positionOf(const blur::Part& part) const;
    bool isDrawn(const blur::Part& part) const;

    /// What has happened to a part, so that it can happen on other PCs as well: with the way it goes, and how far.
    struct Done {
        PartName part;
        Opening how;
        float amount;
    };
    /// What such a part does by itself: a click opens it, or shuts it again, and the wheel does it bit by bit.
    std::optional<Done> use(const Moved& moved, bool isWheel, float notches, const Frame& camera, Sounds& sounds);
    /// `amount`: 0 is shut, 1 as far as the action goes. Without an action it stays on the way it went last. Nothing: nothing has moved.
    std::optional<Done> move(const Moved& moved, const Opening& how, float amount, const Frame& camera, Sounds& sounds);
    /// The same after another player has done it on his PC. He may have sounds that aren't here: then one hears the usual ones.
    void moveLike(const Done& done, const Frame& camera, Sounds& sounds);
    /// Plays a sound from where a part is.
    void play(const std::string& sound, const blur::Part& part, float volume, const Frame& camera, Sounds& sounds) const;

    /// Puts every part that is on its way, or open, where it belongs in this picture.
    void moveParts(float seconds, const Frame& camera, Sounds& sounds);
    bool hasOpenParts() const { return !m_going.empty(); }

    /// What the game's physics shall do with a part. It happens where the game does such things itself: Game::onReadyCar().
    struct Order {
        const blur::DrawnCar* car;
        blur::Part* part;
        float degrees; ///< it may swing so far. 0: it is fastened
    };
    std::vector<Order> takeOrders() { return std::exchange(m_orders, {}); }

private:
    /// A part on its way, or open.
    struct Going {
        Action action;
        Way way; ///< ... and what that is in the car
        Motion motion;
        float seconds = 1;
        PartSounds sounds;
        bool isAjar = false; ///< open so far that one will hear it fall shut
        Frame shut, last;    ///< where it sat before, and where the plugin put it last. In what it hangs on
    };

    Moved movedPart(blur::Part& part) const;
    Vec3 placeOf(const Active& active, bool isInside) const;
    void prepare(const std::string& sound, Sounds& sounds) const;
    std::string soundOf(const std::string& sound) const;

    std::uint32_t m_handle;
    blur::DrawnCar* m_drawn;
    std::uint32_t m_number;
    const blur::CarRecord* m_record; ///< what the game knows about it, or null
    Files m_files;
    Settings m_settings;
    Box m_cabin;
    std::vector<Active> m_active;
    std::map<blur::Part*, Going, std::less<>> m_going;
    std::vector<Order> m_orders;
};

} // namespace triggers
