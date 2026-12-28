#pragma once
// Plays the sounds of doors, lids and motors, from the side where the part is. They are what is in ordinary .wav files.

#include "Math.hpp"

#include <windows.h>

#include <mmreg.h>

#include <atomic>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct IDirectSound8;
struct IDirectSoundBuffer;

namespace triggers {

struct Wave {
    WAVEFORMATEX format{};
    std::string_view samples; ///< a part of the file
};

/// Nothing when it isn't a .wav file, or one that is packed in some way.
std::optional<Wave> waveFrom(std::string_view file);

/// How a sound arrives at the camera.
struct Heard {
    float volume = 1; ///< 0 to 1
    float side = 0;   ///< -1 (left) to 1 (right)
    float pitch = 1;  ///< 2 is an octave higher
};

/// `volume` is that of a sound which is near.
Heard heardFrom(const Frame& camera, const Vec3& place, float volume);

class Sounds {
public:
    Sounds() = default;
    Sounds(const Sounds&) = delete;
    Sounds& operator=(const Sounds&) = delete;

    /// The game's window: Windows only lets a program be heard that has one.
    void setWindow(HWND window) { m_window = window; }

    bool has(const std::string& name) const { return m_buffers.contains(name); }
    /// `file` is what is in the .wav file. When it is empty or can't be played, this name stays silent.
    void add(const std::string& name, std::string_view file);
    /// All whose names begin like this.
    void forget(std::string_view beginning);

    void play(const std::string& name, Heard heard);

    /// Goes on for as long as it is asked for in every picture; `owner` tells apart what sounds at the same time.
    void keepPlaying(const void* owner, const std::string& name, Heard heard);

    /// Once per picture, after everything has been asked for.
    void update();

private:
    struct Loop {
        IDirectSoundBuffer* buffer = nullptr;
        bool isWanted = false;
        float volume = 0;
    };

    bool begin();
    IDirectSoundBuffer* bufferFor(const Wave& wave);
    IDirectSoundBuffer* copyOf(const std::string& name);

    std::atomic<HWND> m_window = nullptr;
    IDirectSound8* m_sound = nullptr;
    bool m_failed = false;
    std::map<std::string, IDirectSoundBuffer*> m_buffers; ///< each time one is heard, Direct Sound plays a copy of it
    std::vector<IDirectSoundBuffer*> m_playing;
    std::map<const void*, Loop> m_loops;
};

} // namespace triggers
