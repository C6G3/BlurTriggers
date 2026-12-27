#include "Clip.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <iterator>
#include <numbers>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace triggers {
namespace {

// What a .cycle file looks like is written down in docs/formats/blur.md of 26Viewer (https://github.com/C6G3/26Viewer).

using Value = std::array<float, 4>;

/// Reads one thing after the other, and never what isn't there.
class Reader {
public:
    explicit Reader(std::string_view bytes) : m_bytes(bytes) {}

    template <class T>
    T get()
    {
        static_assert(std::is_trivially_copyable_v<T>);
        T value;
        std::memcpy(&value, take(sizeof(T)).data(), sizeof(T));
        return value;
    }
    std::string_view take(std::size_t size)
    {
        if (size > m_bytes.size())
            throw std::runtime_error("it is cut off");
        const std::string_view taken = m_bytes.substr(0, size);
        m_bytes.remove_prefix(size);
        return taken;
    }

private:
    std::string_view m_bytes;
};

/// A turn is kept as the three smaller numbers of its quaternion: the first bit says whether the largest one is below 0, the next two which one
/// that is, and then come the others.
Value turnFrom(std::uint64_t bits, const std::array<int, 3>& widths)
{
    const auto largest = static_cast<std::size_t>(bits >> 1 & 3);
    const bool isNegative = (bits & 1) != 0;
    bits >>= 3;
    Value turn{};
    float sum = 0;
    for (std::size_t i = 0, next = 0; i < turn.size(); ++i) {
        if (i == largest)
            continue;
        const std::uint64_t most = (std::uint64_t{1} << widths[next]) - 1;
        turn[i] = (static_cast<float>(bits & most) / static_cast<float>(most) * 2 - 1) / std::numbers::sqrt2_v<float>;
        sum += turn[i] * turn[i];
        bits >>= widths[next++];
    }
    turn[largest] = std::sqrt(std::max(1 - sum, 0.0f)) * (isNegative ? -1.0f : 1.0f);
    return turn;
}

/// How values are kept: there is a list of channels for each of these.
enum List : std::size_t { kStillVector, kStillNumber, kStillTurn, kVector, kSmallTurn, kNumber, kTurn, kVector16, kVector8, kLists };

/// The smallest value of a vector, and how much there is up to the largest.
struct Range {
    std::array<float, 3> least{}, size{};
};

Value read(Reader& in, List list, const Range& range)
{
    const auto within = [&range](std::size_t axis, float share) { return range.least[axis] + range.size[axis] * share; };
    switch (list) {
    case kStillVector:
    case kVector: {
        const auto value = in.get<std::array<float, 3>>();
        return {value[0], value[1], value[2], 0};
    }
    case kStillTurn:
    case kTurn: {
        const auto words = in.get<std::array<std::uint16_t, 3>>();
        return turnFrom(std::uint64_t{words[0]} << 32 | std::uint64_t{words[1]} << 16 | words[2], {15, 15, 15});
    }
    case kSmallTurn: return turnFrom(in.get<std::uint32_t>(), {9, 10, 10});
    case kVector16: {
        const auto value = in.get<std::array<std::uint16_t, 3>>();
        return {within(0, value[0] / 65535.0f), within(1, value[1] / 65535.0f), within(2, value[2] / 65535.0f), 0};
    }
    case kVector8: {
        const auto value = in.get<std::array<std::uint8_t, 3>>();
        return {within(0, value[0] / 255.0f), within(1, value[1] / 255.0f), within(2, value[2] / 255.0f), 0};
    }
    default: return {in.get<float>(), 0, 0, 0};
    }
}

/// Between two turns, the short way round.
Value between(const Value& from, Value to, float share)
{
    float sum = 0;
    for (std::size_t i = 0; i < from.size(); ++i)
        sum += from[i] * to[i];
    float length = 0;
    for (std::size_t i = 0; i < from.size(); ++i) {
        to[i] = from[i] * (1 - share) + (sum < 0 ? -to[i] : to[i]) * share;
        length += to[i] * to[i];
    }
    length = std::sqrt(length);
    for (float& value : to)
        value /= length > 1e-6f ? length : 1;
    return to;
}

} // namespace

Clip::Clip(std::string_view file)
{
    constexpr std::uint32_t kVersion = 15, kOldVersion = 14, kMostBones = 1024;
    enum Kind : unsigned { kTurns, kPlace, kSize, kKinds };

    Reader in(file);
    const auto version = in.get<std::uint32_t>();
    if (version != kVersion && version != kOldVersion)
        throw std::runtime_error("it isn't a .cycle file of this game");
    in.take(version == kVersion ? 88 : 64); // two places nobody needs
    const auto frameCount = in.get<std::uint32_t>();
    const auto lastFrame = in.get<float>(), perSecond = in.get<float>();
    const auto boneCount = in.get<std::uint32_t>();
    if (boneCount > kMostBones || !(lastFrame >= 0) || !(perSecond > 0) || frameCount > 100'000)
        throw std::runtime_error("it is damaged");
    in.take(boneCount);
    if (in.get<std::uint32_t>() != boneCount)
        throw std::runtime_error("it is damaged");
    for (std::uint32_t i = 0; i < boneCount; ++i) {
        Track track;
        track.m_part = in.take(in.get<std::uint32_t>());
        track.m_last = lastFrame;
        m_tracks.push_back(std::move(track));
    }
    m_seconds = lastFrame / perSecond;

    // Which channels there are: 64 x the number of the bone + what of it. What isn't one of these three is something for cameras.
    in.get<std::uint32_t>(); // how many, and that is what the lists say as well
    const auto counts = in.get<std::array<std::uint16_t, kLists>>();
    struct Entry {
        List list;
        Track::Channel* channel;
        Range range;
    };
    std::vector<Entry> still, moving;
    for (std::size_t list = 0; list < kLists; ++list)
        for (std::uint16_t i = 0; i < counts[list]; ++i) {
            const auto number = in.get<std::uint16_t>();
            const std::size_t bone = number / 64, kind = number % 64;
            Track::Channel* channel = nullptr;
            if (bone < m_tracks.size() && kind < kKinds)
                channel = std::array{&m_tracks[bone].m_turn, &m_tracks[bone].m_place, &m_tracks[bone].m_size}[kind];
            (list < kVector ? still : moving).push_back({static_cast<List>(list), channel, {}});
        }

    in.get<std::uint32_t>(); // how much room the values take that stay the same
    for (Entry& entry : moving)
        if (entry.list == kVector16 || entry.list == kVector8)
            entry.range = in.get<Range>();
    const auto add = [](const Entry& entry, float frame, const Value& value) {
        // A part of the clip begins with the frame the one before it has ended with.
        if (entry.channel != nullptr && (entry.channel->frames.empty() || entry.channel->frames.back() < frame)) {
            entry.channel->frames.push_back(frame);
            entry.channel->values.push_back(value);
        }
    };
    for (const Entry& entry : still)
        add(entry, 0, read(in, entry.list, entry.range));
    if (moving.empty())
        return;

    // The others: at the beginning of every part of the clip, and then the frames in between, for each channel its own ones.
    const auto partCount = in.get<std::uint32_t>();
    in.take(8);
    if (partCount < 2 || partCount > 4096)
        throw std::runtime_error("it is damaged");
    std::vector<std::uint16_t> ends;
    for (std::uint32_t i = 1; i < partCount; ++i)
        ends.push_back(in.get<std::array<std::uint16_t, 4>>()[2]);
    in.take(4);
    float start = 0;
    for (const std::uint16_t end : ends) {
        for (const Entry& entry : moving)
            add(entry, start, read(in, entry.list, entry.range));
        in.take(12);
        std::vector<std::string_view> frames;
        for (std::size_t i = 0; i < moving.size(); ++i)
            frames.push_back(in.take(in.get<std::uint8_t>()));
        for (std::size_t i = 0; i < moving.size(); ++i)
            for (const char frame : frames[i])
                add(moving[i], start + static_cast<float>(static_cast<unsigned char>(frame)), read(in, moving[i].list, moving[i].range));
        start = end;
    }
    for (const Entry& entry : moving)
        add(entry, start, read(in, entry.list, entry.range));
}

Value Clip::Track::Channel::at(float frame, bool isTurn, const Value& otherwise) const
{
    if (frames.empty())
        return otherwise;
    const auto next = static_cast<std::size_t>(std::ranges::upper_bound(frames, frame) - frames.begin());
    if (next == 0 || next == frames.size())
        return values[next == 0 ? 0 : next - 1];
    const float share = (frame - frames[next - 1]) / (frames[next] - frames[next - 1]);
    const Value &from = values[next - 1], &to = values[next];
    if (isTurn)
        return between(from, to, share);
    Value value;
    for (std::size_t i = 0; i < value.size(); ++i)
        value[i] = from[i] + (to[i] - from[i]) * share;
    return value;
}

Clip::Track::Place Clip::Track::placeAt(float frame) const
{
    const Value turn = m_turn.at(frame, true, {0, 0, 0, 1}), place = m_place.at(frame, false, {}), size = m_size.at(frame, false, {1, 1, 1, 0});
    // The game's cameras keep the opposite of a turn, so to speak: axesOf() is made for them.
    return {axesOf({-turn[0], -turn[1], -turn[2], turn[3]}), {place[0], place[1], place[2]}, {size[0], size[1], size[2]}};
}

Movement Clip::Track::at(float share) const
{
    const Place first = placeAt(0), now = placeAt(std::clamp(share, 0.0f, 1.0f) * m_last);
    const auto stretch = [](float before, float after) { return std::abs(before) > 1e-4f ? after / before : 1.0f; };
    const Vec3 size{stretch(first.size.x, now.size.x), stretch(first.size.y, now.size.y), stretch(first.size.z, now.size.z)};
    // First to where the part has its own zero point and directions, then from there to where it is now.
    const auto moved = [&](const Vec3& direction) {
        const Vec3 own = first.axes.toLocal(direction);
        return now.axes.toWorld({own.x * size.x, own.y * size.y, own.z * size.z});
    };
    return {{moved({1, 0, 0}), moved({0, 1, 0}), moved({0, 0, 1})}, now.place - moved(first.place)};
}

bool Clip::Track::moves() const { return m_turn.frames.size() > 1 || m_place.frames.size() > 1 || m_size.frames.size() > 1; }

} // namespace triggers
