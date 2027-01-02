#pragma once
// Connects the triggers with the running game: finds the cars whose triggers the player can use, listens to the mouse, and says what is to be
// seen and heard.

#include "Car.hpp"
#include "Input.hpp"
#include "Painter.hpp"
#include "Scripts.hpp"
#include "Settings.hpp"
#include "WavSounds.hpp"
#include "Together.hpp"
#include "Triggers.hpp"
#include "game/Cameras.hpp"
#include "game/Cars.hpp"
#include "game/Network.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace triggers {

class Game {
public:
    explicit Game(const Files& files);

    /// The game has moved its cameras for the next picture.
    void onCameras(const blur::Cameras& cameras, float seconds);

    /// The game gets a car ready for the next picture.
    void onReadyCar(blur::DrawnCar* car);

    void onWindowMessage(UINT message, WPARAM wParam, LPARAM lParam)
    {
        m_input.hear(message, wParam, lParam);
    }

    /// The network's turn in this picture, in a race with others.
    void onNetwork(float seconds);
    /// A message has come from another player. True: it was for the plugin.
    bool onMessage(const blur::NetMessage& message, std::uint8_t kind, std::uint8_t sender);

    // For scripts, which can do with a part of a car what the plugin does: the car whose trigger has run the last one, or the one the player
    // sits in. From any thread; it happens in the next picture. All of them say whether the car has the part.

    /// Moves it. `amount`: 0 is shut, 1 as far as the action goes. Without an action it stays on the way it went last.
    bool move(PartName part, const Opening& how, float amount);
    /// What the plugin itself does when somebody clicks on such a part, or turns the wheel there.
    bool use(PartName part, bool isWheel, float notches);
    /// Plays a sound from where the part is.
    bool play(const std::string& sound, PartName part, float volume);
    /// Lets a sound go on from where a part is, in the car the player sits in: Car::keepSounding().
    bool keepSounding(const std::string& sound, PartName part, float volume, float pitch);
    /// How far a part is open, and where it is going: 0 to 1.
    std::optional<Car::Position> positionOf(PartName part) const;

    // The same for a clip of the car. They say whether it has this one.

    /// Holds a part of the car the player sits in: Car::hold(). In the next picture, and until something else is said.
    bool hold(PartName part, const Car::Held& how);

    /// What the bubble of one of its triggers says: Car::label(). It says whether there is a car now.
    bool label(const std::string& trigger, std::vector<std::string> texts);

    /// What the car the player sits in does now, for scripts.
    struct Numbers {
        float speed = 0;    ///< metres per second
        float revs = 0, revLimit = 0;
        float gear = 0;     ///< -1 is reverse
        float throttle = 0, brake = 0, steering = 0;
        float hands = 0;    ///< how far the driver has turned the steering wheel, in degrees, to the right
        float isEngineOn = 0, hasLights = 0, hasHighBeam = 0, isHandbrakeOn = 0, isOnTheGround = 0;
        Vec3 acceleration;  ///< in g: to the right, up, forward
        float seconds = 0;  ///< of the game, since the race began here: they pass slower in slow motion
    };
    std::optional<Numbers> numbers() const;

    /// Plays it up to `amount`: 1 is its end, 0 its beginning. `seconds` for all of it, 0: as long as it is. The sound is heard for as long.
    bool animate(const std::string& clip, float amount, float seconds, const std::string& sound);
    std::optional<Car::Position> positionOf(const std::string& clip) const;

private:
    /// A car whose triggers the player can use, or could once in this race. What is open there stays in its mind.
    struct Met {
        std::unique_ptr<Car> car;
        float staysAwake = 0; ///< for so many seconds, when it is no longer his
        bool isAwake = false;
    };
    /// A trigger of one of them, or none.
    struct Spot {
        Car* car = nullptr;
        int trigger = -1;

        Car::Active& operator*() const { return car->triggers()[trigger]; }
        Car::Active* operator->() const { return &**this; }
        explicit operator bool() const { return car != nullptr; }
        friend bool operator==(const Spot&, const Spot&) = default;
    };

    void forgetRace();
    void meetCars(std::uint32_t followed, float seconds);
    Met& meet(std::uint32_t handle, const blur::Vehicle& vehicle);
    void readSettings();
    void forgetTriggersOf(const Car& car);
    Spot findAt(const std::vector<Handle>& handles, const std::vector<Spot>& spots, const Picture& picture);
    void listen(const Input::News& news, const Picture& picture);
    void use(Spot spot, const Command* command, Event event, float notches);
    void letGo(const std::vector<int>& cameUp, const std::vector<int>& held);
    void readNumbers(const blur::DrawnCar& car, float seconds);
    Car& carOfScripts() { return m_asked != nullptr ? *m_asked : *m_current; }
    void tellOthers(const Car& car, const std::optional<Car::Done>& done);
    void hearOthers();
    void answerScripts();
    void tellScripts();
    void paint(const Picture& picture, const std::vector<Handle>& handles, const std::vector<Spot>& spots, bool isPlaying, float seconds);
    void trace(const Picture& picture, const std::vector<Handle>& handles, const std::vector<Spot>& spots);

    Files m_files;
    bool m_isShared; ///< others find the player's clips and sounds in the tree of BlurAddOns
    Input m_input;
    Pointer m_pointer;
    Painter m_painter;
    wav::Player m_sounds;
    Frame m_camera; ///< in the world. One hears from there, too

    std::uint32_t m_own = 0; ///< the player's own car in this race
    Together m_together;
    std::vector<Moving> m_heard; ///< what other players have moved since the last picture

    std::vector<Met> m_cars;
    Car* m_current = nullptr; ///< the one he sits in, or was in last
    Car* m_asked = nullptr;   ///< the one whose trigger has run a script since then
    Spot m_at;                ///< where the pointer is
    Spot m_used;              ///< the one that was used last. It stays while the mouse does, wherever the part goes
    Picture::Pixel m_usedAt;

    /// A button or a key that is still down, and what its trigger wants to run when it comes up.
    struct Pressed {
        int code; ///< VK_LBUTTON, VK_MBUTTON, or that of the key
        Click then;
    };
    std::vector<Pressed> m_pressed;

    /// What a script wants.
    struct Request {
        enum class Kind { Move, Click, Wheel, Play, KeepSounding, Animate, Hold, Label } kind;
        PartName part;
        Opening how;
        float amount; ///< how far, how many notches, or how loud
        std::string sound;
        std::string clip;
        Car::Held held{};
        std::string trigger{};
        std::vector<std::string> texts{};
        float pitch = 1;
    };
    bool ask(Request request);
    bool isHere(PartName part) const;
    struct Known {
        PartName name;
        Car::Position position;
        bool isThere;
    };
    mutable std::mutex m_mutex; ///< for these
    std::vector<Car::Order> m_orders;
    std::vector<Request> m_requests;
    std::vector<Known> m_known; ///< the parts of the car that scripts mean
    std::vector<std::pair<std::string, Car::Position>> m_knownClips; ///< and its clips, by their keys
    std::set<std::string> m_badClips;                                ///< ... and those that can't move it
    std::string m_knownAddOn;                                        ///< and what its add-on is called
    std::vector<PartName> m_knownHere; ///< the parts of the one he sits in
    std::optional<Numbers> m_numbers;
    Vec3 m_velocity;                   ///< in the picture before
    std::atomic<bool> m_turnsWheels = true;

    using Clock = std::chrono::steady_clock;
    Clock::time_point m_lastPicture{};
    Clock::time_point m_read{}; ///< when the settings were looked at
    Clock::time_point m_traced{};
};

} // namespace triggers
