#pragma once

#include <memory>
#include <string>
#include <vector>

#include "app/Simulation.hpp"
#include "raylib.h"

// Viewer settings shared by every view.
struct ViewState {
    bool paused = false;
    float speedMultiplier = 1.0f;  // simulated seconds per real second
    bool showVision = false;       // draw every creature's vision radius
    float zoom = 1.0f;             // focus mode: 1 = the whole world fits
    Vector2 zoomCenter = {0, 0};   // focus mode: world point in the middle when zoomed in
};

using SimulationList = std::vector<std::unique_ptr<Simulation>>;

// All raylib drawing lives in this class. It only *reads* the simulations;
// the simulation code knows nothing about rendering.
//
// Two screens:
//   - grid:  every run as a small live tile, plus a "+" tile to add one
//   - focus: one run full-size, with HUD, inspector and trait plots
//
// The layout functions are static and public, so main.cpp uses exactly the
// same rectangles for mouse clicks as the renderer uses for drawing.
class Renderer {
public:
    // ---- Layout ----
    static std::vector<Rectangle> gridTiles(int tileCount);
    static Rectangle tileWorldArea(Rectangle tile);    // part of a tile that shows the world
    static Rectangle tileCloseButton(Rectangle tile);  // the small "x" in a tile's corner
    static Rectangle focusWorldArea();                 // world area in focus mode

    // Camera that fits the whole world into `area`, centred.
    static Camera2D cameraFor(const World& world, Rectangle area);

    // Camera for focus mode, including the user's zoom.
    static Camera2D focusCamera(const World& world, const ViewState& view);

    // ---- Drawing ----
    void drawGrid(const SimulationList& simulations, bool showAddTile, const ViewState& view) const;
    void drawFocused(const Simulation& simulation, int index, int count, const ViewState& view) const;
    void drawSeedPrompt(const std::string& typedSeed) const;

private:
    void drawWorld(const World& world, Rectangle area, Camera2D camera, bool showVision, int selectedId) const;
    void drawTile(const Simulation& simulation, Rectangle tile) const;
    void drawAddTile(Rectangle tile) const;
    void drawGridBar(const SimulationList& simulations, const ViewState& view) const;
    void drawFocusHud(const Simulation& simulation, int index, int count, const ViewState& view) const;
    void drawInspector(const Simulation& simulation) const;
    void drawPlots(const Simulation& simulation) const;
};
