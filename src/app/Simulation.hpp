#pragma once

#include "sim/Stats.hpp"
#include "sim/World.hpp"

// One independent run shown in the viewer: a world, its statistics history,
// and which creature (if any) the user is inspecting in it.
//
// The viewer holds several of these side by side. They never share state,
// so each one evolves on its own, driven only by its seed.
struct Simulation {
    explicit Simulation(const Config& config) : world(config) {
        history.update(world);  // sample at t = 0
    }

    void step() {
        world.step();
        history.update(world);
    }

    // Start this run over with the SAME seed. With an unchanged environment,
    // the replay is identical, which is a quick visual check of determinism.
    void restart() {
        world.reset(world.config().seed);
        history.clear();
        history.update(world);
        selectedId = -1;
    }

    World world;
    StatsHistory history;
    int selectedId = -1;  // creature being inspected, -1 for none
};
