#pragma once
// What can be clicked, and which of it the pointer is at. Everything here is worked out from numbers; Game.cpp asks the
// running game for them.

#include "Math.hpp"
#include "Parts.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace triggers {

/// How a part can be moved.
struct Action {
    enum class Kind {
        None,
        Open,   ///< turns it around its hinge
        Slide,  ///< moves it in a straight line
        Loosen, ///< the game's physics move it
        Lower = 5, ///< a side window goes down into its door, see wayIntoTheDoor(). (Other players are told these numbers, and there 4 is a clip)
    };
    Kind kind = Kind::None;
    float degrees = 0; ///< of Open and Loosen
    Vec3 slide;        ///< of Slide: metres to the right, up, forward

    /// It goes evenly, and one hears it all the way. Everything else swings, as if a hand had pushed it.
    bool hasMotor() const { return kind == Kind::Slide || kind == Kind::Lower; }
};

/// What one hears: names of .wav files, or nothing.
struct PartSounds {
    std::string open;  ///< when it begins to open
    std::string close; ///< when it falls shut
    std::string move;  ///< as long as it moves: it has a motor
};

/// How a part opens, and shuts again.
struct Opening {
    Action action;
    float seconds = 0.8f; ///< for the whole way
    PartSounds sounds;
};

/// How such a part opens when nobody says anything else. With an action of one's own it may sound different, too.
Opening usualOpening(PartName part, const std::optional<Action>& action = {});

/// What the player can do at a trigger. Release: what he has pressed there comes up again.
enum class Event : unsigned { Left = 1, Right = 2, Middle = 4, Wheel = 8, Key = 16, Release = 32 };

/// One thing that can be done at a trigger. The bubble shows it: its first button, and its text.
struct Command {
    std::string textShut, textOpen;
    std::string script, function;      ///< what happens then: a function of a script, or without one a function of the plugin
    std::string release;               ///< the function of the script for when the button or the key comes up again
    std::vector<Event> buttons;        ///< what it listens to
    int key = 0;                       ///< does the same as a click. A virtual key code of Windows

    bool listensTo(Event event) const;
    /// The function that is built in: the part opens and shuts, or the clip is played to its end and back. "function": "open"
    bool opensPart() const { return script.empty() && function == "open"; }
};

/// A trigger, as the settings have it.
struct Trigger : Command {
    enum class View { Anywhere, Inside, Outside };

    std::string name;
    std::vector<std::string> cars;     ///< only in these, small letters. Empty: in all
    std::optional<PartName> part;      ///< what it sits on. Nothing: on the car itself
    std::string clip;                  ///< it is open when this clip has been played: "roof.cycle"
    std::vector<Command> more;         ///< a knob, say, that is turned and pressed as well

    // Where it is. Nothing: Parts.cpp knows a good place.
    std::optional<Vec3> point;         ///< in the car
    std::optional<Vec3> pointInside;   ///< the same for someone who sits in there
    std::optional<Vec3> hinge, axis;   ///< the line the part turns around

    // How it looks, and from where one can use it.
    std::uint32_t colour = 0x28A8FF;   ///< red, green, blue
    float size = 1;                    ///< of bubble, line and dot
    float reach = 0.35f;               ///< metres from the line of sight through the pointer
    float distance = 9;                ///< metres from the camera
    View view = View::Anywhere;

    /// What such an event does here, or null.
    const Command* commandFor(Event event) const;
};

/// The picture that is being taken: from where, how wide, and how many pixels it has.
struct Picture {
    Frame camera;
    float fieldOfView = 1; ///< radians, from the lower edge to the upper one
    float width = 1920, height = 1080;

    struct Pixel {
        float x = 0, y = 0;
    };
    /// Nothing when it is behind the camera.
    std::optional<Pixel> pixelOf(const Vec3& world) const;
    /// The direction from the camera through a pixel, of length 1.
    Vec3 through(Pixel pixel) const;
};

/// A trigger in this picture.
struct Handle {
    bool isInSight = false; ///< the car has it, it can be used now, and nothing is in between
    Vec3 place;             ///< in the world
    float reach = 0.35f;
};

/// The handle the pointer is at, by its number, or -1. `current` is the one it was at: that one lets go a little later, so
/// that a bubble doesn't flicker at the edge.
int handleAt(const std::vector<Handle>& handles, const Picture& picture, Picture::Pixel pointer, int current);

/// Whether a camera sits in the cabin.
bool isInCabin(const Vec3& camera);

/// The small pointer that comes when the mouse moves, and goes again.
class Pointer {
public:
    struct Settings {
        float hideAfter = 3; ///< seconds. 0: it stays
        float speed = 1, size = 1;
        bool middle = false; ///< it always is in the middle of the picture
    };

    /// `right` and `down`: steps of the mouse. `isBusy`: it is over something, so it stays.
    void update(const Settings& settings, const Picture& picture, float right, float down, bool isBusy, float seconds);
    /// At once: the game shows something else.
    void hide()
    {
        m_still = 1000;
        m_shown = 0;
        m_awake = false;
    }

    Picture::Pixel pixel(const Picture& picture) const { return {m_x * picture.width, m_y * picture.height}; }
    bool isAwake() const { return m_awake; }
    bool isInUse() const { return m_awake && m_still < 3; } ///< not only there: somebody moves it
    float shown() const { return m_shown; } ///< 0 to 1

private:
    float m_x = 0.5f, m_y = 0.5f; ///< shares of the picture
    float m_still = 1000;         ///< seconds without a movement
    float m_shown = 0;
    bool m_awake = false;
};

/// Something that comes and goes softly: 0 is gone, 1 is there.
float faded(float value, bool isThere, float seconds, float duration);

} // namespace triggers
