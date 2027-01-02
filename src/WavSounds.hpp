#pragma once
// Plays ordinary .wav files for cars: horns, sirens, doors, motors, clicks in the cabin. Each comes from the side where it is, and gets quieter with the
// distance. Windows plays them (Direct Sound), beside the sound of the game.
//
// BlurAddOns and BlurTriggers bring this file along, because each of them can be installed alone; it is the same in both.

#include <windows.h>

#include <mmreg.h>

#include <dsound.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wav {

struct Wave {
    WAVEFORMATEX format{};
    std::span<const char> samples; ///< a part of the file
};

/// Nothing when it isn't a .wav file, or one that is packed in some way.
inline std::optional<Wave> waveFrom(std::span<const char> file)
{
    const auto number = [&](std::size_t at) {
        std::uint32_t value = 0;
        std::memcpy(&value, file.data() + at, sizeof(value));
        return value;
    };
    const auto says = [&](std::size_t at, const char* word) { return std::memcmp(file.data() + at, word, 4) == 0; };
    if (file.size() < 12 || !says(0, "RIFF") || !says(8, "WAVE"))
        return std::nullopt;

    Wave wave;
    for (std::size_t at = 12; at + 8 <= file.size();) {
        const std::span<const char> content = file.subspan(at + 8, std::min<std::size_t>(number(at + 4), file.size() - at - 8));
        if (says(at, "fmt ") && content.size() >= 16) {
            std::memcpy(&wave.format, content.data(), 16);
            if (wave.format.wFormatTag == WAVE_FORMAT_EXTENSIBLE && content.size() >= 40)
                std::memcpy(&wave.format.wFormatTag, content.data() + 24, 2); // what it really is
        }
        if (says(at, "data"))
            wave.samples = content;
        at += 8 + content.size() + content.size() % 2;
    }
    WAVEFORMATEX& format = wave.format;
    const bool isPlain = format.wFormatTag == WAVE_FORMAT_PCM && (format.wBitsPerSample == 8 || format.wBitsPerSample == 16)
                      && (format.nChannels == 1 || format.nChannels == 2) && format.nSamplesPerSec >= DSBFREQUENCY_MIN
                      && format.nSamplesPerSec <= DSBFREQUENCY_MAX && format.nBlockAlign == format.nChannels * format.wBitsPerSample / 8;
    if (!isPlain)
        return std::nullopt;
    format.cbSize = 0;
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    wave.samples = wave.samples.first(wave.samples.size() - wave.samples.size() % format.nBlockAlign);
    return wave.samples.size() >= DSBSIZE_MIN && wave.samples.size() <= DSBSIZE_MAX ? std::optional(wave) : std::nullopt;
}

/// How a sound arrives at the camera.
struct Heard {
    float volume = 1; ///< 0 to 1
    float side = 0;   ///< -1 (left) to 1 (right)
    float pitch = 1;  ///< 2 is an octave higher
};

/// The window of the game: Windows only lets a program be heard that has one.
inline HWND gameWindow()
{
    HWND found = nullptr;
    const auto look = [](HWND window, LPARAM result) -> BOOL {
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER) != nullptr)
            return TRUE;
        *reinterpret_cast<HWND*>(result) = window;
        return FALSE;
    };
    EnumWindows(look, reinterpret_cast<LPARAM>(&found));
    return found;
}

/// For one thread.
class Player {
public:
    /// `complain` gets to know what can't be played.
    explicit Player(std::function<void(const std::string&)> complain) : m_complain(std::move(complain)) {}
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    bool has(const std::string& name) const { return m_buffers.contains(name); }
    /// `file` is what is in the .wav file. When it is empty or can't be played, this name stays silent.
    void add(const std::string& name, std::span<const char> file)
    {
        const std::optional<Wave> wave = waveFrom(file);
        if (!wave && !file.empty())
            m_complain(std::format("The sound {} is no .wav file with 8 or 16 bits.", name));
        m_buffers.emplace(name, wave && begin() ? bufferFor(*wave) : nullptr);
    }
    /// All whose names begin like this.
    void forget(std::string_view beginning)
    {
        std::erase_if(m_buffers, [beginning](auto& entry) {
            const bool isMeant = entry.first.starts_with(beginning);
            if (isMeant)
                release(entry.second);
            return isMeant;
        });
    }

    /// Plays it to its end, once.
    void play(const std::string& name, Heard heard)
    {
        constexpr std::size_t kMost = 24;
        IDirectSoundBuffer* const buffer = heard.volume > kSilent && m_playing.size() < kMost ? copyOf(name) : nullptr;
        if (buffer == nullptr)
            return;
        set(buffer, heard);
        buffer->Play(0, 0, 0);
        m_playing.push_back({buffer, heard.volume});
    }
    /// Everything that play() has begun goes away within a moment.
    void fade()
    {
        for (Playing& one : m_playing)
            one.fades = true;
    }

    /// Goes on for as long as it is asked for in every picture; `owner` tells apart what sounds at the same time.
    void keepPlaying(const void* owner, const std::string& name, Heard heard)
    {
        Loop& loop = m_loops[owner];
        if (loop.name != name) {
            release(loop.buffer);
            loop.name = name;
        }
        const bool isNew = loop.buffer == nullptr;
        if (isNew && heard.volume > kSilent)
            loop.buffer = copyOf(name);
        if (loop.buffer == nullptr)
            return;
        loop.isWanted = true;
        loop.volume = heard.volume;
        set(loop.buffer, heard);
        if (isNew)
            loop.buffer->Play(0, 0, DSBPLAY_LOOPING);
    }

    /// Once per picture, after everything has been asked for.
    void update()
    {
        const Clock::time_point now = Clock::now();
        const float seconds = std::chrono::duration<float>(now - std::exchange(m_last, now)).count();
        /// A motor stops within a few pictures, without a crackle. False: nothing is left of it.
        const auto fades = [share = std::exp(-seconds * 40)](IDirectSoundBuffer* buffer, float& volume) {
            volume *= share;
            if (buffer != nullptr && volume > 0.02f)
                buffer->SetVolume(volumeOf(volume));
            return buffer != nullptr && volume > 0.02f;
        };
        std::erase_if(m_playing, [&fades](Playing& one) {
            DWORD status = 0;
            const bool isOver = FAILED(one.buffer->GetStatus(&status)) || (status & DSBSTATUS_PLAYING) == 0 || (one.fades && !fades(one.buffer, one.volume));
            if (isOver)
                release(one.buffer);
            return isOver;
        });
        std::erase_if(m_loops, [&fades](auto& entry) {
            Loop& loop = entry.second;
            if (std::exchange(loop.isWanted, false) || fades(loop.buffer, loop.volume))
                return false;
            release(loop.buffer);
            return true;
        });
    }

private:
    using Clock = std::chrono::steady_clock;
    static constexpr float kSilent = 0.001f;

    struct Playing {
        IDirectSoundBuffer* buffer;
        float volume;
        bool fades = false;
    };
    struct Loop {
        std::string name;
        IDirectSoundBuffer* buffer = nullptr;
        bool isWanted = false;
        float volume = 0;
    };

    /// What Direct Sound calls a volume: hundredths of a decibel, 0 is full.
    static LONG volumeOf(float volume) { return volume <= kSilent ? DSBVOLUME_MIN : std::clamp(static_cast<LONG>(2000 * std::log10(volume)), DSBVOLUME_MIN + 0L, 0L); }
    /// How much quieter the other side is, in the same unit.
    static LONG sideOf(float side)
    {
        const float quieter = -2000 * std::log10(1 - 0.85f * std::min(std::abs(side), 1.0f));
        return static_cast<LONG>(side < 0 ? -quieter : quieter);
    }
    static void set(IDirectSoundBuffer* buffer, Heard heard)
    {
        buffer->SetVolume(volumeOf(heard.volume));
        buffer->SetPan(sideOf(heard.side));
        WAVEFORMATEX format{};
        if (SUCCEEDED(buffer->GetFormat(&format, sizeof(format), nullptr)))
            buffer->SetFrequency(static_cast<DWORD>(std::clamp(static_cast<float>(format.nSamplesPerSec) * heard.pitch, float{DSBFREQUENCY_MIN}, float{DSBFREQUENCY_MAX})));
    }
    static void release(IDirectSoundBuffer*& buffer)
    {
        if (IDirectSoundBuffer* const old = std::exchange(buffer, nullptr))
            old->Release();
    }

    bool begin()
    {
        if (m_sound != nullptr || m_failed)
            return m_sound != nullptr;
        const HWND window = gameWindow();
        if (window == nullptr)
            return false;
        if (FAILED(DirectSoundCreate8(nullptr, &m_sound, nullptr)) || FAILED(m_sound->SetCooperativeLevel(window, DSSCL_PRIORITY))) {
            m_failed = true;
            if (m_sound != nullptr)
                m_sound->Release();
            m_sound = nullptr;
            m_complain("There is no sound: Windows has no device for it.");
        }
        return m_sound != nullptr;
    }

    /// Null when Windows can't play it.
    IDirectSoundBuffer* bufferFor(const Wave& wave)
    {
        WAVEFORMATEX format = wave.format;
        DSBUFFERDESC about{};
        about.dwSize = sizeof(about);
        about.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_STATIC | DSBCAPS_GLOBALFOCUS; // the game doesn't fall silent behind other windows either
        about.dwBufferBytes = static_cast<DWORD>(wave.samples.size());
        about.lpwfxFormat = &format;
        IDirectSoundBuffer* buffer = nullptr;
        void *first = nullptr, *second = nullptr;
        DWORD firstSize = 0, secondSize = 0;
        if (FAILED(m_sound->CreateSoundBuffer(&about, &buffer, nullptr)) || FAILED(buffer->Lock(0, 0, &first, &firstSize, &second, &secondSize, DSBLOCK_ENTIREBUFFER))) {
            release(buffer);
            return nullptr;
        }
        std::memcpy(first, wave.samples.data(), firstSize);
        buffer->Unlock(first, firstSize, second, secondSize);
        return buffer;
    }
    /// What is heard is always a copy, so that the same sound can be heard several times at once.
    IDirectSoundBuffer* copyOf(const std::string& name)
    {
        const auto found = m_buffers.find(name);
        IDirectSoundBuffer* copy = nullptr;
        if (found != m_buffers.end() && found->second != nullptr)
            m_sound->DuplicateSoundBuffer(found->second, &copy);
        return copy;
    }

    std::function<void(const std::string&)> m_complain;
    IDirectSound8* m_sound = nullptr; ///< never let go: it is there until the game ends
    bool m_failed = false;
    std::map<std::string, IDirectSoundBuffer*> m_buffers;
    std::vector<Playing> m_playing;
    std::map<const void*, Loop> m_loops;
    Clock::time_point m_last = Clock::now();
};

} // namespace wav
