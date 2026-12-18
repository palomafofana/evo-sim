#pragma once

#include "raylib.h"
#include "sim/Stats.hpp"
#include "sim/World.hpp"

// Everything the viewer shows that is not part of the simulation itself.
struct ViewState {
    bool paused = false;
    float speedMultiplier = 1.0f;  // simulated seconds per real second
    bool showVision = false;       // draw every creature's vision radius
    int selectedId = -1;           // id of the creature being inspected, -1 for none
};

// All raylib drawing lives in this class, and it only *reads* the World.
// The simulation knows nothing about rendering, so you could swap this
// file for an SFML version without changing the simulation code.
class Renderer {
public:
    void draw(const World& world, const StatsHistory& history, const ViewState& view) const;

    // Converts a mouse position into world coordinates (for click-to-inspect).
    Vector2 screenToWorld(Vector2 screenPosition, const World& world) const;

    // How many world units one screen pixel covers at the current zoom.
    float worldUnitsPerPixel(const World& world) const;

private:
    Camera2D makeCamera(const World& world) const;

    void drawWorld(const World& world, const ViewState& view) const;
    void drawHud(const World& world, const ViewState& view) const;
    void drawSelectedCreature(const World& world, const ViewState& view) const;
    void drawPlots(const World& world, const StatsHistory& history) const;
};
