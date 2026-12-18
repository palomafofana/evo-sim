// evosim: the interactive viewer for the Stage 2 ecosystem.
//
// The loop follows the classic "fixed timestep" pattern:
//   - the simulation always advances in equal steps of config.dt (1/60 s)
//   - each frame, we add (real time elapsed x speed multiplier) to an
//     accumulator and run as many fixed steps as fit
// So the simulation gives the same results at any frame rate (60 Hz,
// 120 Hz ProMotion, or a laggy frame), and fast-forward is just "more
// steps per frame". Rendering never changes what evolves.

#include <cmath>
#include <string>

#include "app/Renderer.hpp"
#include "raylib.h"
#include "sim/Stats.hpp"
#include "sim/World.hpp"

namespace {

// Safety valve: if the simulation can't keep up (e.g. x256 with thousands of
// creatures), drop the backlog instead of freezing ("spiral of death").
constexpr int kMaxStepsPerFrame = 2000;

// Select the creature closest to the mouse, if one is close enough.
int pickCreatureAt(const World& world, Vec2 point, float maxDistance) {
    int bestId = -1;
    float bestDistanceSquared = maxDistance * maxDistance;
    for (const Creature& creature : world.creatures()) {
        float d2 = distanceSquared(point, creature.position);
        if (d2 < bestDistanceSquared) {
            bestDistanceSquared = d2;
            bestId = creature.id;
        }
    }
    return bestId;
}

void handleInput(World& world, StatsHistory& history, ViewState& view, const Renderer& renderer) {
    Config& config = world.config();

    if (IsKeyPressed(KEY_SPACE)) view.paused = !view.paused;
    if (IsKeyPressed(KEY_RIGHT_BRACKET)) view.speedMultiplier = std::fmin(view.speedMultiplier * 2.0f, 256.0f);
    if (IsKeyPressed(KEY_LEFT_BRACKET)) view.speedMultiplier = std::fmax(view.speedMultiplier * 0.5f, 0.25f);
    if (IsKeyPressed(KEY_V)) view.showVision = !view.showVision;

    // Change the environment while it runs, then watch the population adapt.
    if (IsKeyPressed(KEY_UP)) config.foodSpawnPerSecond += 5.0f;
    if (IsKeyPressed(KEY_DOWN)) config.foodSpawnPerSecond = std::fmax(0.0f, config.foodSpawnPerSecond - 5.0f);
    if (IsKeyPressed(KEY_P)) config.predationEnabled = !config.predationEnabled;
    if (IsKeyPressed(KEY_S)) config.seasonsEnabled = !config.seasonsEnabled;

    if (IsKeyPressed(KEY_R)) {
        world.reset(config.seed + 1);  // new seed, so each reset is a different run
        history.clear();
        view.selectedId = -1;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        Vector2 mouse = renderer.screenToWorld(GetMousePosition(), world);
        float clickRadius = 20.0f * renderer.worldUnitsPerPixel(world);  // 20 screen pixels
        view.selectedId = pickCreatureAt(world, {mouse.x, mouse.y}, clickRadius);
    }
}

}  // namespace

int main(int argc, char** argv) {
    Config config;
    if (argc > 1) {
        config.seed = static_cast<std::uint32_t>(std::stoul(argv[1]));  // optional: ./evosim <seed>
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "evo-sim: Stage 2 ecosystem");
    SetWindowMinSize(900, 600);

    // Grow the window to about 90% of the screen (a 14" MacBook is only about 1512x982 points).
    int monitor = GetCurrentMonitor();
    int windowWidth = GetMonitorWidth(monitor) * 9 / 10;
    int windowHeight = GetMonitorHeight(monitor) * 9 / 10;
    if (windowWidth > 0 && windowHeight > 0) {
        SetWindowSize(windowWidth, windowHeight);
        SetWindowPosition((GetMonitorWidth(monitor) - windowWidth) / 2, (GetMonitorHeight(monitor) - windowHeight) / 2);
    }
    SetTargetFPS(60);

    World world(config);
    StatsHistory history;
    Renderer renderer;
    ViewState view;
    history.update(world);  // sample at t = 0

    float accumulator = 0.0f;  // simulated seconds waiting to be run

    while (!WindowShouldClose()) {
        handleInput(world, history, view, renderer);

        if (!view.paused) {
            // Clamp the frame time so dragging the window doesn't cause a huge jump.
            float frameTime = std::fmin(GetFrameTime(), 0.1f);
            accumulator += frameTime * view.speedMultiplier;

            int steps = 0;
            while (accumulator >= world.config().dt && steps < kMaxStepsPerFrame) {
                world.step();
                history.update(world);
                accumulator -= world.config().dt;
                ++steps;
            }
            if (steps == kMaxStepsPerFrame) {
                accumulator = 0.0f;  // couldn't keep up; drop the backlog
            }
        } else if (IsKeyPressed(KEY_N)) {
            world.step();  // single step while paused, for debugging
            history.update(world);
        }

        BeginDrawing();
        renderer.draw(world, history, view);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
