#pragma once

#include <cmath>

// A tiny 2D vector type for the simulation.
//
// The simulation code deliberately does NOT use raylib's Vector2. Keeping the
// core free of any graphics dependency means it can run headless (for fast
// experiments and tests) and the renderer can be swapped without touching it.
struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2() = default;
    Vec2(float xValue, float yValue) : x(xValue), y(yValue) {}

    Vec2 operator+(Vec2 other) const { return {x + other.x, y + other.y}; }
    Vec2 operator-(Vec2 other) const { return {x - other.x, y - other.y}; }
    Vec2 operator*(float scale) const { return {x * scale, y * scale}; }

    Vec2& operator+=(Vec2 other) {
        x += other.x;
        y += other.y;
        return *this;
    }

    float lengthSquared() const { return x * x + y * y; }
    float length() const { return std::sqrt(lengthSquared()); }

    // Unit vector pointing at a given angle (radians, 0 = +x axis).
    static Vec2 fromAngle(float radians) { return {std::cos(radians), std::sin(radians)}; }
};

inline float distanceSquared(Vec2 a, Vec2 b) { return (a - b).lengthSquared(); }

// Angle (radians) of the vector pointing from `from` to `to`.
inline float angleTowards(Vec2 from, Vec2 to) {
    Vec2 d = to - from;
    return std::atan2(d.y, d.x);
}
