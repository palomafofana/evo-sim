// evosim: the interactive viewer for the Stage 2 ecosystem.
//
// It runs several independent simulations (one per seed) side by side, so
// you can watch how much evolution depends on chance:
//   - grid view:  every run as a live tile; click one to open it
//   - focus view: one run full-size, with plots and a creature inspector
//
// Usage:  ./evosim            -> four views, seeds 1 to 4
//         ./evosim 7 7 42     -> one view per seed given (a repeated seed
//                                gives identical twins: determinism in action)
//
// Time follows the "fixed timestep" pattern: every world always advances in
// equal steps of config.dt, and each frame runs as many steps as the real
// time elapsed (times the speed multiplier) allows. Results never depend on
// the frame rate, and every view stays at exactly the same simulated time.

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include "app/Renderer.hpp"
#include "app/Simulation.hpp"
#include "raylib.h"

namespace {

constexpr int kMaxViews = 16;
constexpr int kMaxSeedDigits = 9;  // keeps the number inside a 32-bit seed

// Real time we allow the simulation per frame (seconds). If the worlds can't
// keep up (many views at x256), we drop the backlog instead of freezing the
// window, which is known as avoiding the "spiral of death".
constexpr double kSimulationBudgetPerFrame = 0.012;

// Everything the viewer keeps track of.
struct App {
    SimulationList simulations;

    // The environment is shared: food rate, predation and seasons are the
    // same in every view, so differences between views come only from the
    // seed (chance). That is what makes the side-by-side comparison fair.
    Config environment;

    ViewState view;
    Renderer renderer;
    int focusedIndex = -1;  // -1 means the grid is showing

    bool seedPromptOpen = false;
    std::string typedSeed;

    float accumulator = 0.0f;  // simulated seconds waiting to be run
};

// ---------------------------------------------------------------------------
// Managing views
// ---------------------------------------------------------------------------

void addView(App& app, std::uint32_t seed) {
    if (static_cast<int>(app.simulations.size()) >= kMaxViews) return;
    Config config = app.environment;
    config.seed = seed;
    app.simulations.push_back(std::make_unique<Simulation>(config));
}

void closeView(App& app, int index) {
    app.simulations.erase(app.simulations.begin() + index);
    if (app.focusedIndex == index) {
        app.focusedIndex = -1;  // the open view was closed: back to the grid
    } else if (app.focusedIndex > index) {
        app.focusedIndex--;  // keep pointing at the same view after the erase
    }
}

// Copy the shared environment settings into every world.
void applyEnvironment(App& app) {
    for (auto& simulation : app.simulations) {
        Config& config = simulation->world.config();
        config.foodSpawnPerSecond = app.environment.foodSpawnPerSecond;
        config.predationEnabled = app.environment.predationEnabled;
        config.dietEnabled = app.environment.dietEnabled;
        config.seasonsEnabled = app.environment.seasonsEnabled;
    }
}

bool canAddView(const App& app) { return static_cast<int>(app.simulations.size()) < kMaxViews; }

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

// While the "add a view" box is open, the keyboard types into it and nothing else.
void handleSeedPrompt(App& app) {
    // GetCharPressed returns each typed character once, then 0 when the queue is empty.
    for (int character = GetCharPressed(); character != 0; character = GetCharPressed()) {
        bool isDigit = character >= '0' && character <= '9';
        if (isDigit && static_cast<int>(app.typedSeed.size()) < kMaxSeedDigits) {
            app.typedSeed.push_back(static_cast<char>(character));
        }
    }
    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !app.typedSeed.empty()) {
        app.typedSeed.pop_back();
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        std::uint32_t seed = app.typedSeed.empty()
                                 ? static_cast<std::uint32_t>(GetRandomValue(1, 999999))
                                 : static_cast<std::uint32_t>(std::stoul(app.typedSeed));
        addView(app, seed);
        app.seedPromptOpen = false;
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        app.seedPromptOpen = false;
    }
}

void openSeedPrompt(App& app) {
    if (!canAddView(app)) return;
    app.seedPromptOpen = true;
    app.typedSeed.clear();
}

// Keys that work the same in the grid and in focus mode.
void handleSharedKeys(App& app) {
    ViewState& view = app.view;
    if (IsKeyPressed(KEY_SPACE)) view.paused = !view.paused;
    if (IsKeyPressed(KEY_RIGHT_BRACKET)) view.speedMultiplier = std::fmin(view.speedMultiplier * 2.0f, 256.0f);
    if (IsKeyPressed(KEY_LEFT_BRACKET)) view.speedMultiplier = std::fmax(view.speedMultiplier * 0.5f, 0.25f);
    if (IsKeyPressed(KEY_V)) view.showVision = !view.showVision;

    // Change the environment for every view at once, then watch them adapt.
    Config& environment = app.environment;
    bool changed = false;
    if (IsKeyPressed(KEY_UP)) {
        environment.foodSpawnPerSecond += 5.0f;
        changed = true;
    }
    if (IsKeyPressed(KEY_DOWN)) {
        environment.foodSpawnPerSecond = std::fmax(0.0f, environment.foodSpawnPerSecond - 5.0f);
        changed = true;
    }
    if (IsKeyPressed(KEY_P)) {
        environment.predationEnabled = !environment.predationEnabled;
        changed = true;
    }
    if (IsKeyPressed(KEY_D)) {
        environment.dietEnabled = !environment.dietEnabled;
        changed = true;
    }
    if (IsKeyPressed(KEY_S)) {
        environment.seasonsEnabled = !environment.seasonsEnabled;
        changed = true;
    }
    if (changed) applyEnvironment(app);
}

void handleGridInput(App& app) {
    if (IsKeyPressed(KEY_A)) {
        openSeedPrompt(app);
        return;
    }
    if (IsKeyPressed(KEY_R)) {
        for (auto& simulation : app.simulations) simulation->restart();
    }

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;

    Vector2 mouse = GetMousePosition();
    int viewCount = static_cast<int>(app.simulations.size());
    bool showAddTile = canAddView(app);
    std::vector<Rectangle> tiles = Renderer::gridTiles(viewCount + (showAddTile ? 1 : 0));

    for (int i = 0; i < viewCount; ++i) {
        // Check the close button first: it sits inside the tile.
        if (CheckCollisionPointRec(mouse, Renderer::tileCloseButton(tiles[i]))) {
            closeView(app, i);
            return;
        }
        if (CheckCollisionPointRec(mouse, tiles[i])) {
            app.focusedIndex = i;
            app.view.zoom = 1.0f;
            return;
        }
    }
    if (showAddTile && CheckCollisionPointRec(mouse, tiles.back())) {
        openSeedPrompt(app);
    }
}

// Select the creature closest to `point`, if one is close enough.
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

// Zoom with the mouse wheel, keeping the point under the cursor where it is.
void handleZoom(const World& world, ViewState& view) {
    const float wheel = GetMouseWheelMove();
    if (wheel == 0.0f) return;

    const Vector2 mouse = GetMousePosition();
    const Vector2 before = GetScreenToWorld2D(mouse, Renderer::focusCamera(world, view));
    view.zoom = std::clamp(view.zoom * std::exp(wheel * 0.15f), 1.0f, 12.0f);

    // Pick the centre that puts `before` back under the cursor, but stay inside the world.
    const Rectangle area = Renderer::focusWorldArea();
    const float scale = Renderer::focusCamera(world, view).zoom;
    view.zoomCenter = {
        std::clamp(before.x - (mouse.x - area.x - area.width * 0.5f) / scale, 0.0f, world.config().worldWidth),
        std::clamp(before.y - (mouse.y - area.y - area.height * 0.5f) / scale, 0.0f, world.config().worldHeight)};
}

void handleFocusInput(App& app) {
    Simulation& simulation = *app.simulations[static_cast<size_t>(app.focusedIndex)];

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_G)) {
        app.focusedIndex = -1;
        return;
    }
    if (IsKeyPressed(KEY_X)) {
        closeView(app, app.focusedIndex);
        return;
    }
    if (IsKeyPressed(KEY_TAB)) {
        app.focusedIndex = (app.focusedIndex + 1) % static_cast<int>(app.simulations.size());
        return;
    }
    if (IsKeyPressed(KEY_R)) {
        simulation.restart();
    }

    handleZoom(simulation.world, app.view);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        Camera2D camera = Renderer::focusCamera(simulation.world, app.view);
        Vector2 mouse = GetScreenToWorld2D(GetMousePosition(), camera);
        float clickRadius = 20.0f / camera.zoom;  // 20 screen pixels, in world units
        simulation.selectedId = pickCreatureAt(simulation.world, {mouse.x, mouse.y}, clickRadius);
    }
}

void handleInput(App& app) {
    if (app.seedPromptOpen) {
        handleSeedPrompt(app);
        return;
    }
    handleSharedKeys(app);
    if (app.focusedIndex >= 0) {
        handleFocusInput(app);
    } else {
        handleGridInput(app);
    }
}

// ---------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------

void stepAll(App& app) {
    for (auto& simulation : app.simulations) simulation->step();
}

void advanceSimulations(App& app) {
    if (app.simulations.empty()) {
        app.accumulator = 0.0f;
        return;
    }

    if (app.view.paused) {
        app.accumulator = 0.0f;
        // Single step while paused (focus mode only, so N isn't swallowed by the grid).
        if (app.focusedIndex >= 0 && !app.seedPromptOpen && IsKeyPressed(KEY_N)) stepAll(app);
        return;
    }

    // Clamp the frame time so dragging the window doesn't cause a huge jump.
    float frameTime = std::fmin(GetFrameTime(), 0.1f);
    app.accumulator += frameTime * app.view.speedMultiplier;

    const float dt = app.environment.dt;
    const double start = GetTime();
    while (app.accumulator >= dt) {
        stepAll(app);  // every view advances together, so they stay in sync
        app.accumulator -= dt;
        if (GetTime() - start > kSimulationBudgetPerFrame) {
            app.accumulator = 0.0f;  // couldn't keep up: drop the backlog
            break;
        }
    }
}

void draw(const App& app) {
    BeginDrawing();
    if (app.focusedIndex >= 0) {
        app.renderer.drawFocused(*app.simulations[static_cast<size_t>(app.focusedIndex)], app.focusedIndex,
                                 static_cast<int>(app.simulations.size()), app.view);
    } else {
        app.renderer.drawGrid(app.simulations, canAddView(app), app.view);
    }
    if (app.seedPromptOpen) {
        app.renderer.drawSeedPrompt(app.typedSeed);
    }
    EndDrawing();
}

}  // namespace

int main(int argc, char** argv) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "evo-sim: Stage 2 ecosystem");
    SetWindowMinSize(900, 600);
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);  // ESC means "back to grid" here; quit by closing the window (Cmd+Q)

    // Grow the window to about 90% of the screen (a 14" MacBook is only about 1512x982 points).
    int monitor = GetCurrentMonitor();
    int windowWidth = GetMonitorWidth(monitor) * 9 / 10;
    int windowHeight = GetMonitorHeight(monitor) * 9 / 10;
    if (windowWidth > 0 && windowHeight > 0) {
        SetWindowSize(windowWidth, windowHeight);
        SetWindowPosition((GetMonitorWidth(monitor) - windowWidth) / 2, (GetMonitorHeight(monitor) - windowHeight) / 2);
    }

    App app;

    // One view per seed on the command line, or seeds 1 to 4 by default.
    for (int i = 1; i < argc && i <= kMaxViews; ++i) {
        addView(app, static_cast<std::uint32_t>(std::stoul(argv[i])));
    }
    if (app.simulations.empty()) {
        for (std::uint32_t seed = 1; seed <= 4; ++seed) addView(app, seed);
    }

    while (!WindowShouldClose()) {
        handleInput(app);
        advanceSimulations(app);
        draw(app);
    }

    CloseWindow();
    return 0;
}
