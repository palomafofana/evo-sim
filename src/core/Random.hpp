#pragma once

#include <cstdint>
#include <random>

// One seeded random number generator for the whole simulation.
//
// Why this matters: if every random decision (spawn positions, mutations,
// wandering) comes from one seeded engine, then the same seed + same config
// always produces the exact same run. That makes experiments reproducible
// and bugs repeatable, which is something interviewers like to hear about.
class Random {
public:
    explicit Random(std::uint32_t seed) : engine_(seed) {}

    void reseed(std::uint32_t seed) { engine_.seed(seed); }

    // Uniform float in [min, max).
    float uniform(float min, float max) {
        std::uniform_real_distribution<float> dist(min, max);
        return dist(engine_);
    }

    // Normally distributed float (bell curve) with the given mean and standard deviation.
    float normal(float mean, float stddev) {
        std::normal_distribution<float> dist(mean, stddev);
        return dist(engine_);
    }

    // Returns true with probability p (0..1).
    bool chance(float p) { return uniform(0.0f, 1.0f) < p; }

    // Random angle in radians, [0, 2*pi).
    float angle() { return uniform(0.0f, 6.28318530718f); }

private:
    std::mt19937 engine_;
};
