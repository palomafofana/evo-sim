#pragma once

#include "core/Vec2.hpp"
#include "sim/Genome.hpp"

// Plain data structs for the things that live in the world.
// The rules that act on them are in World.cpp.

struct Food {
    Vec2 position;
    bool alive = true;  // set to false when eaten; removed at the end of the step
};

struct Creature {
    int id = 0;          // unique for the whole run, so the GUI can follow one creature
    int parentId = -1;   // -1 for the starting population
    int generation = 0;  // 0 for the starting population, parent's generation + 1 for children

    Genome genome;

    Vec2 position;
    float heading = 0.0f;  // direction of travel in radians
    float facing = 0.0f;   // smoothed heading, only for drawing (the rules never read it)
    float energy = 0.0f;
    float age = 0.0f;      // seconds
    float recoveryTimer = 0.0f;  // seconds of slow recovery left after a kill (only with diets on)
    bool sprinting = false;    // chasing prey right now (only with diets on)
    int childrenCount = 0;

    bool alive = true;  // set to false on death; removed at the end of the step

    // Body mass is the area of the disc (proportional to radius^2) in this 2D world.
    float mass() const { return genome.size * genome.size; }
};
