#pragma once
// A clip: a movement of parts that somebody has made with another program, a roof that folds itself away, say. It is a .cycle file, as the
// game has them for the trucks, diggers and forklifts beside its tracks: every "bone" in there is called like a part of the 3D model.

#include "Math.hpp"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace triggers {

/// How something is moved, turned and stretched: what is at p comes to turn.toWorld(p) + shift. The directions may have another length than 1.
struct Movement {
    Axes turn;
    Vec3 shift;

    Vec3 of(const Vec3& point) const { return turn.toWorld(point) + shift; }
    /// The same for something that stands there.
    Frame of(const Frame& frame) const
    {
        return {{turn.toWorld(frame.axes.right), turn.toWorld(frame.axes.up), turn.toWorld(frame.axes.forward)}, of(frame.place)};
    }
};

class Clip {
public:
    /// Throws std::runtime_error when it isn't a clip, or a damaged one.
    explicit Clip(std::string_view file);

    /// What moves one part. Seen from what the part hangs on.
    class Track {
    public:
        const std::string& part() const { return m_part; } ///< "e_wing_top"
        /// From where it is at the beginning of the clip to where it is at `share` of it, 0 to 1. So it doesn't matter where the program that
        /// made the clip has the zero point of the part: the car as it is when nothing has moved is the beginning.
        Movement at(float share) const;
        bool moves() const;

    private:
        friend class Clip;
        using Value = std::array<float, 4>;
        /// The values of one thing at some of the frames.
        struct Channel {
            std::vector<float> frames;
            std::vector<Value> values;

            Value at(float frame, bool isTurn, const Value& otherwise) const;
        };
        struct Place {
            Axes axes;
            Vec3 place, size;
        };
        Place placeAt(float frame) const;

        std::string m_part;
        Channel m_turn, m_place, m_size;
        float m_last = 0; ///< frame
    };

    const std::vector<Track>& tracks() const { return m_tracks; }
    float seconds() const { return m_seconds; } ///< how long it is

private:
    std::vector<Track> m_tracks;
    float m_seconds = 0;
};

} // namespace triggers
