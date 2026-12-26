#pragma once
// Points, directions and turns as the game counts them: x is right, y is up, z is forward. Lengths are metres.

#include <cmath>
#include <numbers>

namespace triggers {

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kRadians = kPi / 180.0f; ///< degrees x this = radians

struct Vec3 {
    float x = 0, y = 0, z = 0;

    friend Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend Vec3 operator*(const Vec3& a, float f) { return {a.x * f, a.y * f, a.z * f}; }
    friend bool operator==(const Vec3&, const Vec3&) = default;
};

inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

/// Length 1; `otherwise` when there is no direction in it.
inline Vec3 normalized(const Vec3& a, const Vec3& otherwise)
{
    const float size = length(a);
    return size > 1e-6f ? a * (1.0f / size) : otherwise;
}

/// `point` turned around a direction of length 1. Around "up", more is further to the right.
inline Vec3 turnedAround(const Vec3& point, const Vec3& axis, float angle)
{
    const float c = std::cos(angle), s = std::sin(angle);
    return point * c + cross(axis, point) * s + axis * (dot(axis, point) * (1 - c));
}

/// How something stands: where its right side, its top and its front point. All of length 1.
struct Axes {
    Vec3 right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, 1};

    Vec3 toWorld(const Vec3& local) const { return right * local.x + up * local.y + forward * local.z; }
    Vec3 toLocal(const Vec3& world) const { return {dot(world, right), dot(world, up), dot(world, forward)}; }
    friend bool operator==(const Axes&, const Axes&) = default;
};

/// The way the game's cameras write down how they stand.
struct Quaternion {
    float x = 0, y = 0, z = 0, w = 1;
};

inline Axes axesOf(const Quaternion& q)
{
    return {{1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y - q.w * q.z), 2 * (q.x * q.z + q.w * q.y)},
            {2 * (q.x * q.y + q.w * q.z), 1 - 2 * (q.x * q.x + q.z * q.z), 2 * (q.y * q.z - q.w * q.x)},
            {2 * (q.x * q.z - q.w * q.y), 2 * (q.y * q.z + q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y)}};
}

/// How something stands, and where: twelve numbers, in the order the game has them.
struct Frame {
    Axes axes;
    Vec3 place;

    Vec3 toWorld(const Vec3& local) const { return axes.toWorld(local) + place; }
    Vec3 toLocal(const Vec3& world) const { return axes.toLocal(world - place); }

    /// Turned around a line through a point.
    Frame turnedAround(const Vec3& point, const Vec3& axis, float angle) const
    {
        const auto turn = [&](const Vec3& direction) { return triggers::turnedAround(direction, axis, angle); };
        return {{turn(axes.right), turn(axes.up), turn(axes.forward)}, turn(place - point) + point};
    }

    friend bool operator==(const Frame&, const Frame&) = default;
};
static_assert(sizeof(Frame) == 48);

} // namespace triggers
