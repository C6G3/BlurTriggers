#include "Together.hpp"

#include "game/Cars.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <string>
#include <type_traits>
#include <utility>

namespace triggers {
namespace {

constexpr std::array<char, 3> kMark{'B', 'T', 'R'};
constexpr std::uint8_t kVersion = 1; ///< who says something of another version isn't understood
constexpr int kClip = 4; ///< what comes in the place of an action when it is a clip. Until 0.3 there were none

constexpr float kAgain[] = {0.1f, 0.3f, 0.6f, 1.5f, 3.0f}; ///< seconds from one time to the next
constexpr float kQuickest = 0.05f;                         ///< the wheel of the mouse can move a part many times in a second
constexpr std::size_t kLongestName = 40;                   ///< of a sound or a clip
constexpr float kWidest = 360, kLongest = 5, kSlowest = 60; ///< degrees, metres, seconds: no part of a car needs more

void put(std::vector<std::byte>& bytes, const void* data, std::size_t size)
{
    const auto* from = static_cast<const std::byte*>(data);
    bytes.insert(bytes.end(), from, from + size);
}

template <class T>
void put(std::vector<std::byte>& bytes, const T& value)
{
    static_assert(std::is_trivially_copyable_v<T>);
    put(bytes, &value, sizeof(value));
}

void put(std::vector<std::byte>& bytes, const std::string& name)
{
    const std::size_t size = std::min(name.size(), kLongestName);
    put(bytes, static_cast<std::uint8_t>(size));
    put(bytes, name.data(), size);
}

/// It comes from somebody one may not know: whatever isn't there is 0, and whatever can't be spoils it all.
class Reader {
public:
    explicit Reader(std::span<const std::byte> bytes) : m_bytes(bytes) {}

    template <class T>
    T get()
    {
        T value{};
        m_isGood = m_isGood && m_bytes.size() >= sizeof(T);
        if (m_isGood) {
            std::memcpy(&value, m_bytes.data(), sizeof(T));
            m_bytes = m_bytes.subspan(sizeof(T));
        }
        return value;
    }
    float number(float least, float most)
    {
        const auto value = get<float>();
        m_isGood = m_isGood && value >= least && value <= most; // also false for what isn't a number at all
        return m_isGood ? value : 0;
    }
    int below(int end)
    {
        const int value = get<std::uint8_t>();
        m_isGood = m_isGood && value < end;
        return m_isGood ? value : 0;
    }
    /// The name of a sound or a clip: never a way to another folder.
    std::string name()
    {
        const auto size = static_cast<std::size_t>(below(static_cast<int>(kLongestName) + 1));
        m_isGood = m_isGood && m_bytes.size() >= size;
        if (!m_isGood)
            return "";
        std::string text(reinterpret_cast<const char*>(m_bytes.data()), size);
        m_bytes = m_bytes.subspan(size);
        m_isGood = text.find_first_of("/\\:*?\"<>|") == std::string::npos && std::ranges::none_of(text, [](char letter) { return static_cast<unsigned char>(letter) < ' '; });
        return text;
    }
    bool isGood() const { return m_isGood; }

private:
    std::span<const std::byte> m_bytes;
    bool m_isGood = true;
};

} // namespace

void Together::tell(std::uint8_t own, const Moving& moving)
{
    const Key key = keyOf(moving);
    Turn& turn = m_turns[key];
    turn = {static_cast<std::uint16_t>(turn.count + 1), own};
    const auto [place, isNew] = m_told.try_emplace(key);
    Told& told = place->second;
    const float wait = !isNew && told.times <= 1 ? std::min(told.untilNext, kQuickest) : 0;
    told = {moving, turn.count, 0, wait};
}

void Together::step(float seconds, const Send& send)
{
    for (auto entry = m_told.begin(); entry != m_told.end();) {
        Told& told = entry->second;
        told.untilNext -= seconds;
        if (told.untilNext > 0) {
            ++entry;
            continue;
        }
        send(write(told));
        if (told.times == static_cast<int>(std::size(kAgain)))
            entry = m_told.erase(entry);
        else {
            told.untilNext = kAgain[told.times++];
            ++entry;
        }
    }
}

std::vector<std::byte> Together::write(const Told& told)
{
    const Moving& moving = told.moving;
    std::vector<std::byte> out;
    put(out, kMark);
    put(out, kVersion);
    put(out, told.count);
    put(out, moving.car);
    put(out, static_cast<std::uint8_t>(moving.part.kind));
    put(out, static_cast<std::uint8_t>(moving.part.place));
    put(out, static_cast<std::uint8_t>(moving.clip.empty() ? static_cast<int>(moving.how.action.kind) : kClip));
    for (const float value : {moving.amount, moving.how.action.degrees, moving.how.action.slide.x, moving.how.action.slide.y, moving.how.action.slide.z, moving.how.seconds})
        put(out, value);
    for (const std::string* name : {&moving.how.sounds.open, &moving.how.sounds.close, &moving.how.sounds.move})
        put(out, *name);
    if (!moving.clip.empty())
        put(out, moving.clip);
    return out;
}

std::optional<Moving> Together::hear(std::uint8_t sender, std::span<const std::byte> message)
{
    Reader in(message);
    if (in.get<std::remove_const_t<decltype(kMark)>>() != kMark || in.get<std::uint8_t>() != kVersion)
        return std::nullopt;
    Turn turn{in.get<std::uint16_t>(), sender};
    Moving moving;
    moving.car = in.get<std::uint8_t>();
    moving.part.kind = in.below(blur::kKinds);
    moving.part.place = in.below(blur::kPlaces);
    Action& action = moving.how.action;
    const int kind = in.below(static_cast<int>(Action::Kind::Lower) + 1); // who has 0.6 or older doesn't know that one, and leaves the message out
    action.kind = kind == kClip ? Action::Kind::None : static_cast<Action::Kind>(kind);
    moving.amount = in.number(0, 1);
    action.degrees = in.number(-kWidest, kWidest);
    for (float* value : {&action.slide.x, &action.slide.y, &action.slide.z})
        *value = in.number(-kLongest, kLongest);
    moving.how.seconds = in.number(0, kSlowest);
    for (std::string* name : {&moving.how.sounds.open, &moving.how.sounds.close, &moving.how.sounds.move})
        *name = in.name();
    if (kind == kClip)
        moving.clip = in.name();
    if (!in.isGood() || (kind == kClip && moving.clip.empty()))
        return std::nullopt;

    const Key key = keyOf(moving);
    Turn& last = m_turns[key];
    if (turn <= last)
        return std::nullopt;
    last = turn;
    m_told.erase(key); // the other one was later
    return moving;
}

void Together::forget()
{
    m_turns.clear();
    m_told.clear();
}

} // namespace triggers
