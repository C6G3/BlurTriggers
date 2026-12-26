#pragma once
// Connects the triggers with the running game: finds the parts of the player's car in its memory, listens to the mouse, moves
// the parts, and says what is to be seen and heard.

#include "Input.hpp"
#include "Painter.hpp"
#include "Settings.hpp"
#include "Sounds.hpp"
#include "Triggers.hpp"
#include "game/Cameras.hpp"
#include "game/Cars.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace triggers {

class Game {
public:
    explicit Game(const Files& files);

    /// The game has moved its cameras for the next picture.
    void onCameras(const blur::Cameras& cameras, float seconds);

    /// The game gets a car ready for the next picture.
    void onReadyCar(const blur::DrawnCar* car);

    void onWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        m_sounds.setWindow(window);
        m_input.hear(message, wParam, lParam);
    }

    // For scripts, which can do with a part of the player's car what the plugin does. From any thread; it happens in the next
    // picture. All of them say whether the car has the part.

    /// Moves it. `amount`: 0 is shut, 1 as far as the action goes. Without an action it stays on the way it went last.
    bool move(PartName part, const Opening& how, float amount);
    /// What the plugin itself does when somebody clicks on such a part, or turns the wheel there.
    bool use(PartName part, bool isWheel, float notches);
    /// Plays a sound from where the part is.
    bool play(const std::string& sound, PartName part, float volume);
    /// How far a part is open, and where it is going: 0 to 1.
    struct Position {
        float amount = 0, aim = 0;
    };
    std::optional<Position> positionOf(PartName part) const;

private:
    /// A part of the car that can be moved.
    struct Moved {
        blur::Part* part = nullptr;
        PartName name;
        Line hinge; ///< in the car
    };

    /// A trigger that this car has.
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

    /// A part on its way, or open.
    struct Going {
        Way way; ///< in the car
        Motion motion;
        float seconds = 1;
        PartSounds sounds;
        bool isAjar = false; ///< open so far that one will hear it fall shut
        Frame shut, last;    ///< where it sat before, and where the plugin put it last. In what it hangs on
    };

    void meetCar();
    void forgetCar();
    Moved movedPart(blur::Part& part) const;
    Vec3 placeOf(const Active& active, bool isInside) const;
    Position positionOf(const blur::Part& part) const;
    bool isOpen(const Active& active) const { return active.opensPart() ? positionOf(*active.on->part).aim > 0.5f : active.isOn; }
    std::vector<Handle> handlesIn(const Picture& picture) const;
    int findAt(const std::vector<Handle>& handles, const Picture& picture);
    void use(Active& active, Event event, float notches);
    void use(const Moved& moved, bool isWheel, float notches);
    void move(const Moved& moved, const Opening& how, float amount);
    void moveParts(float seconds);
    void answerScripts();
    void tellScripts();
    void prepareSound(const std::string& sound);
    void play(const std::string& sound, const Vec3& place, float volume = 1);
    void paint(const Picture& picture, const std::vector<Handle>& handles, bool isPlaying, float seconds);
    void trace(const Picture& picture, const std::vector<Handle>& handles);

    Files m_files;
    Settings m_settings;
    Input m_input;
    Pointer m_pointer;
    Painter m_painter;
    Sounds m_sounds;
    Frame m_camera; ///< in the world. One hears from there, too

    std::uint32_t m_vehicle = 0;               ///< the number behind which the player's car is
    blur::DrawnCar* m_car = nullptr;           ///< ... and what is drawn of it
    std::uint32_t m_number = 0;                ///< which car it is
    const blur::CarRecord* m_record = nullptr; ///< ... and what the game knows about it
    Box m_cabin;
    std::vector<Active> m_active;
    int m_at = -1;   ///< the one the pointer is at, or -1
    int m_used = -1; ///< the one that was used last. It stays while the mouse does, wherever the part goes
    Picture::Pixel m_usedAt;
    std::map<blur::Part*, Going, std::less<>> m_going;

    /// What the game's physics shall do with a part. It happens where the game does such things itself: onReadyCar().
    struct Order {
        blur::Part* part;
        float degrees; ///< it may swing so far. 0: it is fastened
    };
    /// What a script wants.
    struct Request {
        enum class Kind { Move, Click, Wheel, Play } kind;
        PartName part;
        Opening how;
        float amount; ///< how far, how many notches, or how loud
        std::string sound;
    };
    bool ask(Request request);
    struct Known {
        PartName name;
        const blur::Part* part;
        Position position;
        bool isThere;
    };
    mutable std::mutex m_mutex; ///< for these
    std::vector<Order> m_orders;
    std::vector<Request> m_requests;
    std::vector<Known> m_known; ///< the parts of the car

    using Clock = std::chrono::steady_clock;
    Clock::time_point m_lastPicture{};
    Clock::time_point m_read{}; ///< when the settings were looked at
    Clock::time_point m_traced{};
};

} // namespace triggers
