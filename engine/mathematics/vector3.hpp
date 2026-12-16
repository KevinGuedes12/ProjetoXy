#pragma once

#include <cmath>

namespace xy {

struct Vec3 {
    double x{}, y{}, z{};
    bool operator==(const Vec3&) const = default;
};

inline constexpr Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline constexpr Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline constexpr Vec3 operator*(Vec3 a, double scale) { return {a.x * scale, a.y * scale, a.z * scale}; }
inline constexpr double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline bool finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline double magnitude(Vec3 v) { return std::hypot(v.x, v.y, v.z); }
inline double distance(Vec3 a, Vec3 b) { return magnitude(b - a); }
inline Vec3 normalized(Vec3 v) {
    const double length = magnitude(v);
    if (length > 0 && std::isfinite(length)) return {v.x / length, v.y / length, v.z / length};
    return {};
}
inline Vec3 projection(Vec3 v, Vec3 unit_direction) { return unit_direction * dot(v, unit_direction); }

}
