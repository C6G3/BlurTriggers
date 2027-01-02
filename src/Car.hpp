#pragma once
// One car on the track, as long as it is there: which triggers it has and where, which clips, and what of it is open. It keeps that also while
// nobody can use its triggers.

#include "Clip.hpp"
#include "Settings.hpp"
#include "WavSounds.hpp"
#include "Triggers.hpp"
#include "game/Cars.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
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
    void readSettings(wav::Player& sounds);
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
    bool isOpen(const Active& active) const;

    /// Where its triggers are in this picture, one for each. Nobody can use them while the car sleeps.
    void addHandles(const Picture& picture, bool isAwake, std::vector<Handle>& handles) const;

    /// How far a part is open, and where it is going: 0 to 1.
    struct Position {
        float amount = 0, aim = 0;
    };
    Position positionOf(const blur::Part& part) const;
    bool isDrawn(const blur::Part& part) const;
    /// The same for a trigger, whether a hinge or a clip is what opens it.
    Position positionOf(const Active& active) const;

    /// What has happened to a part, so that it can happen on other PCs as well: with the way it goes, and how far. Or a clip was played.
    struct Done {
        PartName part;
        Opening how;
        float amount;
        std::string clip;
    };
    /// What such a part does by itself: a click opens it, or shuts it again, and the wheel does it bit by bit.
    std::optional<Done> use(const Moved& moved, bool isWheel, float notches, const Frame& camera, wav::Player& sounds);
    /// `amount`: 0 is shut, 1 as far as the action goes. Without an action it stays on the way it went last. Nothing: nothing has moved.
    std::optional<Done> move(const Moved& moved, const Opening& how, float amount, const Frame& camera, wav::Player& sounds);
    /// The same after another player has done it on his PC. He may have sounds that aren't here: then one hears the usual ones.
    void moveLike(const Done& done, const Frame& camera, wav::Player& sounds);
    /// Plays a sound from where a part is.
    void play(const std::string& sound, const blur::Part& part, float volume, const Frame& camera, wav::Player& sounds) const;

    /// A sound goes on from where a part is, a fan for example, until this is called again for the same file. `volume` 0 ends it, and `pitch` 2 is
    /// an octave higher. A change comes softly. From outside one hardly hears it.
    void keepSounding(const std::string& sound, const blur::Part& part, float volume, float pitch, wav::Player& sounds);

    /// Plays one of its clips up to `amount`: 1 is its end, 0 its beginning. `seconds` for all of it; 0: as long as it is. `sound` is heard for as
    /// long as it moves something. Nothing: it has no such clip.
    std::optional<Done> animate(const std::string& clip, float amount, float seconds, const std::string& sound, wav::Player& sounds);
    /// The same with a click, which plays it to its end or back, or with the wheel bit by bit.
    std::optional<Done> animate(const std::string& clip, bool isWheel, float notches, wav::Player& sounds);
    /// How far each of its clips has been played, and where it is going.
    std::vector<std::pair<std::string, Position>> clips() const;
    const std::set<std::string>& badClips() const { return m_badClips; }
    /// What its add-on is called in the tree with the files of all. Empty: it has none.
    const std::string& addOn() const { return m_files.addOn(); }

    /// A script holds a part: turned around a line in the car, and moved from where it sits otherwise. It stays so until the script says something
    /// else; what the part does besides comes on top. What is missing here stays as it was said last. The line is that of its hinge at first.
    struct Held {
        std::optional<float> degrees;
        std::optional<Line> line;
        std::optional<Vec3> shift; ///< metres to the right, up, forward
    };
    void hold(const Moved& moved, const Held& how);

    /// A script says what the bubble of a trigger says from now on: a text for each of its commands. None: what the settings say.
    void label(const std::string& trigger, std::vector<std::string> texts);
    /// The text of one of its commands, counted from 0.
    std::string textOf(const Active& active, std::size_t command) const;

    /// Puts every part that is on its way, or open, where it belongs in this picture.
    void moveParts(float seconds, const Frame& camera, wav::Player& sounds);
    bool hasOpenParts() const { return !m_seats.empty(); }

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
    };
    /// A clip, and how far it has been played.
    struct Playing {
        struct Moves {
            blur::Part* part;
            std::size_t track; ///< of the clip
        };
        Clip clip;
        std::vector<Moves> moves;
        Position position;
        float seconds = 1;
        std::string sound;

        bool isMoving() const { return position.amount != position.aim; }
        bool isAtBeginning() const { return position.amount == 0 && position.aim == 0; }
    };
    /// A sound that goes on, see keepSounding(): how it is now, and how it shall be.
    struct Humming {
        const blur::Part* part = nullptr;
        float volume = 0, pitch = 1;
        float wantedVolume = 0, wantedPitch = 1;
    };
    /// A part that isn't where the game has it: where it sat before, and where the plugin put it last. In what it hangs on.
    struct Seat {
        Frame shut, last;
    };

    void readClips();
    void addClip(const std::string& key, const std::string& content);
    std::string keyOfClip(const std::string& name) const;
    std::string whyNoClip(const std::string& name) const;
    Playing* clipFor(const std::string& key);
    const Playing* clipNamed(const std::string& key) const;
    void forgetWhatTheGameHasMoved();
    void moveGoing(float seconds, const Frame& camera, wav::Player& sounds);
    void moveClips(float seconds, const Frame& camera, wav::Player& sounds);
    void hum(float seconds, const Frame& camera, wav::Player& sounds);
    Moved movedPart(blur::Part& part) const;
    Vec3 placeOf(const Active& active, bool isInside) const;
    bool covered(const Active& active, bool inside, const Vec3& eye, const Vec3& localEye, const Vec3& target) const;
    void prepare(const std::string& sound, wav::Player& sounds) const;
    std::string soundOf(const std::string& sound) const;

    std::uint32_t m_handle;
    blur::DrawnCar* m_drawn;
    std::uint32_t m_number;
    const blur::CarRecord* m_record; ///< what the game knows about it, or null
    Files m_files;
    Settings m_settings;
    Box m_cabin;
    std::vector<const blur::Part*> m_panels; ///< opaque body panels, not transparent windows; bounds are read in their displayed frames
    std::vector<Active> m_active;
    std::map<blur::Part*, Going, std::less<>> m_going;
    std::map<std::string, Playing> m_clips; ///< by their names, in small letters, or by their places (shared::keyOf). Those of others when they are needed
    std::set<std::string> m_badClips;       ///< those that can't be used
    std::map<blur::Part*, Way, std::less<>> m_held; ///< by a script
    std::map<std::string, std::vector<std::string>> m_labels; ///< by the names of the triggers, in small letters
    std::map<std::string, Humming> m_humming; ///< by the names of their files, in small letters
    std::map<blur::Part*, Seat, std::less<>> m_seats;
    std::vector<Order> m_orders;
};

} // namespace triggers
