#include "Sounds.hpp"

#include "Log.hpp"

#include <dsound.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

namespace triggers {
namespace {

constexpr float kSilent = 0.001f;

/// What Direct Sound calls a volume: hundredths of a decibel, 0 is full.
LONG volumeOf(float volume)
{
    return volume <= kSilent ? DSBVOLUME_MIN : std::clamp(static_cast<LONG>(2000 * std::log10(volume)), DSBVOLUME_MIN + 0L, 0L);
}

/// How much quieter the other side is, in the same unit.
LONG sideOf(float side)
{
    const float quieter = -2000 * std::log10(1 - 0.85f * std::min(std::abs(side), 1.0f));
    return static_cast<LONG>(side < 0 ? -quieter : quieter);
}

void set(IDirectSoundBuffer* buffer, Heard heard)
{
    buffer->SetVolume(volumeOf(heard.volume));
    buffer->SetPan(sideOf(heard.side));
    WAVEFORMATEX format{};
    if (heard.pitch != 1 && SUCCEEDED(buffer->GetFormat(&format, sizeof(format), nullptr)))
        buffer->SetFrequency(static_cast<DWORD>(std::clamp(static_cast<float>(format.nSamplesPerSec) * heard.pitch, float{DSBFREQUENCY_MIN}, float{DSBFREQUENCY_MAX})));
}

void release(IDirectSoundBuffer*& buffer)
{
    if (buffer != nullptr)
        buffer->Release();
    buffer = nullptr;
}

bool isPlaying(IDirectSoundBuffer* buffer)
{
    DWORD status = 0;
    return SUCCEEDED(buffer->GetStatus(&status)) && (status & DSBSTATUS_PLAYING) != 0;
}

} // namespace

std::optional<Wave> waveFrom(std::string_view file)
{
    const auto number = [&](std::size_t at) {
        std::uint32_t value = 0;
        std::memcpy(&value, file.data() + at, sizeof(value));
        return value;
    };
    if (file.size() < 12 || !file.starts_with("RIFF") || file.substr(8, 4) != "WAVE")
        return std::nullopt;

    Wave wave;
    for (std::size_t at = 12; at + 8 <= file.size();) {
        const std::string_view name = file.substr(at, 4), content = file.substr(at + 8, number(at + 4));
        if (name == "fmt " && content.size() >= 16) {
            std::memcpy(&wave.format, content.data(), 16);
            if (wave.format.wFormatTag == WAVE_FORMAT_EXTENSIBLE && content.size() >= 40)
                std::memcpy(&wave.format.wFormatTag, content.data() + 24, 2); // what it really is
        }
        if (name == "data")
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
    wave.samples.remove_suffix(wave.samples.size() % format.nBlockAlign);
    return wave.samples.size() >= DSBSIZE_MIN && wave.samples.size() <= DSBSIZE_MAX ? std::optional(wave) : std::nullopt;
}

Heard heardFrom(const Frame& camera, const Vec3& place, float volume)
{
    constexpr float kNear = 3; // metres. Twice as far away it is half as loud
    const Vec3 way = place - camera.place;
    return {volume * std::min(kNear / std::max(length(way), kNear), 1.0f), dot(normalized(way, camera.axes.forward), camera.axes.right)};
}

bool Sounds::begin()
{
    if (m_sound != nullptr || m_failed || m_window == nullptr)
        return m_sound != nullptr;
    if (FAILED(DirectSoundCreate8(nullptr, &m_sound, nullptr)) || FAILED(m_sound->SetCooperativeLevel(m_window, DSSCL_PRIORITY))) {
        m_failed = true;
        if (m_sound != nullptr)
            m_sound->Release();
        m_sound = nullptr;
        warning("There is no sound: Windows has no device for it.");
    }
    return m_sound != nullptr;
}

/// Null when Windows can't play it.
IDirectSoundBuffer* Sounds::bufferFor(const Wave& wave)
{
    WAVEFORMATEX format = wave.format;
    DSBUFFERDESC about{};
    about.dwSize = sizeof(about);
    about.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_STATIC;
    about.dwBufferBytes = static_cast<DWORD>(wave.samples.size());
    about.lpwfxFormat = &format;
    IDirectSoundBuffer* buffer = nullptr;
    void *first = nullptr, *second = nullptr;
    DWORD firstSize = 0, secondSize = 0;
    if (FAILED(m_sound->CreateSoundBuffer(&about, &buffer, nullptr))
        || FAILED(buffer->Lock(0, 0, &first, &firstSize, &second, &secondSize, DSBLOCK_ENTIREBUFFER))) {
        release(buffer);
        return nullptr;
    }
    std::memcpy(first, wave.samples.data(), firstSize);
    buffer->Unlock(first, firstSize, second, secondSize);
    return buffer;
}

void Sounds::add(const std::string& name, std::string_view file)
{
    const std::optional<Wave> wave = waveFrom(file);
    if (!wave && !file.empty())
        warning("the sound {} is no .wav file with 8 or 16 bits", name);
    m_buffers.emplace(name, wave && begin() ? bufferFor(*wave) : nullptr);
}

void Sounds::forget(std::string_view beginning)
{
    std::erase_if(m_buffers, [beginning](auto& entry) {
        const bool isMeant = entry.first.starts_with(beginning);
        if (isMeant)
            release(entry.second);
        return isMeant;
    });
}

IDirectSoundBuffer* Sounds::copyOf(const std::string& name)
{
    const auto found = m_buffers.find(name);
    IDirectSoundBuffer* copy = nullptr;
    if (found != m_buffers.end() && found->second != nullptr)
        m_sound->DuplicateSoundBuffer(found->second, &copy);
    return copy;
}

void Sounds::play(const std::string& name, Heard heard)
{
    constexpr std::size_t kMost = 24;
    IDirectSoundBuffer* buffer = heard.volume > kSilent && m_playing.size() < kMost ? copyOf(name) : nullptr;
    if (buffer == nullptr)
        return;
    set(buffer, heard);
    buffer->Play(0, 0, 0);
    m_playing.push_back(buffer);
}

void Sounds::keepPlaying(const void* owner, const std::string& name, Heard heard)
{
    Loop& loop = m_loops[owner];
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

void Sounds::update()
{
    std::erase_if(m_playing, [](IDirectSoundBuffer*& buffer) {
        const bool isOver = !isPlaying(buffer);
        if (isOver)
            release(buffer);
        return isOver;
    });
    std::erase_if(m_loops, [](auto& entry) {
        Loop& loop = entry.second;
        if (std::exchange(loop.isWanted, false))
            return false;
        loop.volume *= 0.6f; // a motor stops within a few pictures, without a crackle
        if (loop.buffer != nullptr && loop.volume > 0.02f) {
            loop.buffer->SetVolume(volumeOf(loop.volume));
            return false;
        }
        release(loop.buffer);
        return true;
    });
}

} // namespace triggers
