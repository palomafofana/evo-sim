#include "app/Renderer.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kPlotPanelHeight = 210.0f;  // statistics panel at the bottom (focus mode)
constexpr float kGridBarHeight = 56.0f;     // info bar at the top (grid mode)
constexpr float kTileGap = 8.0f;
constexpr float kTileHeaderHeight = 40.0f;  // two lines of text above each tile's world

const Color kBackground = {18, 20, 26, 255};
const Color kWorldBackground = {30, 34, 44, 255};
const Color kFoodColor = {110, 200, 110, 255};
const Color kPanelColor = {12, 14, 18, 220};
const Color kTileColor = {24, 27, 34, 255};
const Color kBorderColor = {60, 65, 78, 255};
const Color kHoverColor = {240, 200, 80, 255};
const Color kTextColor = {225, 228, 235, 255};
const Color kDimTextColor = {150, 155, 170, 255};

Vector2 toRaylib(Vec2 v) { return {v.x, v.y}; }

bool isHovered(Rectangle area) { return CheckCollisionPointRec(GetMousePosition(), area); }

float fractionOf(float value, const GeneRange& range) {
    return std::clamp((value - range.min) / range.width(), 0.0f, 1.0f);
}

// Creature colour is its neutral colour gene: relatives share a hue. Families run
// from teal through blue and purple to pink. Green is left out because it means
// food, and red because it marks hunters.
Color colorForCreature(const Creature& creature) {
    float hue = 165.0f + 160.0f * creature.genome.hue;
    return ColorFromHSV(hue, 0.65f, 0.95f);
}

// Draws one creature so that every gene can be seen:
//   size  -> body area         speed -> long, thin body and a faster tail
//   sense -> eye size          diet  -> hunters have a red rim, fins, stripes, a
//   hue   -> colour                     pointed snout and forward-facing eyes; plant-
//                                       eaters a round head with eyes on the sides
// `radius` is in world units and `zoom` is screen pixels per world unit. Details
// too small to see are skipped, which keeps many small tiles fast to draw.
void drawCreature(const Creature& creature, const Config& config, float time, float radius, float zoom) {
    const float speed = fractionOf(creature.genome.speed, config.speedGene);
    const float sense = fractionOf(creature.genome.sense, config.senseGene);
    const float diet = config.dietEnabled ? fractionOf(creature.genome.diet, config.dietGene) : 0.0f;
    const float pixels = radius * zoom;
    const bool resting = creature.digestTimer > 0.0f;

    // How much of a hunter it is: 0 for anything that never attacks, 1 for a pure meat-eater.
    const float menace = config.dietEnabled ? std::clamp((diet - config.minDietToHunt) / (1.0f - config.minDietToHunt), 0.0f, 1.0f)
                                            : 0.0f;

    // Local axes: `forward` points where it faces, `side` is 90 degrees from it.
    const Vec2 forward = Vec2::fromAngle(creature.facing);
    const Vec2 side{-forward.y, forward.x};
    auto toWorld = [&](float along, float across) {
        return toRaylib(creature.position + forward * along + side * across);
    };

    // Stretching one axis and squeezing the other keeps the area the same,
    // so a fast creature doesn't look bigger than it is.
    const float stretch = std::sqrt(1.0f + 1.6f * speed);
    const float halfLength = radius * stretch;
    const float halfWidth = radius / stretch;

    const Color color = colorForCreature(creature);
    const Color dark = ColorBrightness(color, -0.45f);
    const Color rim = menace > 0.0f ? ColorLerp(dark, {255, 45, 45, 255}, 0.5f + 0.5f * menace) : dark;

    // Tail: a wave that runs backwards and swings wider towards the tip.
    // It hangs almost still while a hunter rests to digest a kill.
    if (pixels > 1.8f) {
        const int segments = pixels > 6.0f ? 8 : 4;
        const float length = radius * (1.3f + 0.9f * speed);
        const float phase = time * (5.0f + 16.0f * speed) + static_cast<float>(creature.id % 100);
        const float swingWidth = radius * (resting ? 0.08f : 0.45f);
        Vector2 previous = toWorld(-halfLength * 0.85f, 0.0f);
        for (int i = 1; i <= segments; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(segments);
            const float swing = std::sin(phase - 4.0f * t) * swingWidth * t;
            Vector2 next = toWorld(-halfLength * 0.85f - length * t, swing);
            const float thickness = std::max(radius * (0.45f - 0.33f * t), 0.8f / zoom);
            DrawLineEx(previous, next, thickness, dark);
            if (pixels > 6.0f) DrawCircleV(next, thickness * 0.5f, dark);  // rounds off the joints
            previous = next;
        }
    }

    // Hunters only: a pair of swept-back fins, bigger the more specialised they are.
    // They change the outline, so a hunter stands out even when it is tiny on screen.
    if (menace > 0.0f) {
        const float fin = radius * (0.7f + 0.7f * menace);
        for (float direction : {-1.0f, 1.0f}) {
            Vector2 front = toWorld(halfLength * 0.25f, direction * halfWidth * 0.7f);
            Vector2 back = toWorld(-halfLength * 0.45f, direction * halfWidth * 0.7f);
            Vector2 tip = toWorld(-halfLength * 0.65f, direction * (halfWidth * 0.7f + fin));
            // Mirroring flips the winding order, and raylib only draws one of the two.
            if (direction > 0.0f) DrawTriangle(front, back, tip, rim);
            else DrawTriangle(front, tip, back, rim);
        }
    }

    // Body: an ellipse whose front half narrows into a snout for meat-eaters.
    constexpr int kMaxPoints = 40;
    const int points = pixels > 25.0f ? kMaxPoints : pixels > 6.0f ? 20 : 12;
    auto drawBody = [&](float scale, Color fill) {
        Vector2 fan[kMaxPoints + 2];
        fan[0] = toRaylib(creature.position);
        for (int i = 0; i <= points; ++i) {
            // Backwards, because raylib wants triangles counter-clockwise on screen.
            const float angle = -2.0f * PI * static_cast<float>(i) / static_cast<float>(points);
            const float narrowing = 1.0f - 0.7f * diet * std::max(0.0f, std::cos(angle));
            fan[i + 1] = toWorld(std::cos(angle) * halfLength * scale, std::sin(angle) * halfWidth * narrowing * scale);
        }
        DrawTriangleFan(fan, points + 2, fill);
    };
    if (pixels > 3.0f || menace > 0.0f) {
        drawBody(1.0f, rim);  // dark for grazers, red for hunters
        drawBody(menace > 0.0f ? 0.78f : 0.86f, color);
    } else {
        drawBody(1.0f, color);
    }

    // Hunters only: stripes across the back.
    if (menace > 0.0f && pixels > 4.0f) {
        for (float along : {-0.5f, -0.22f, 0.06f}) {
            const float half = halfWidth * 0.62f * std::sqrt(1.0f - along * along);
            DrawLineEx(toWorld(along * halfLength, -half), toWorld(along * halfLength, half), radius * 0.13f, dark);
        }
    }

    // Eyes: shut while resting.
    if (pixels > 3.0f) {
        const float eyeRadius = radius * (0.15f + 0.27f * sense);
        const float along = halfLength * (0.35f + 0.10f * diet);
        const float across = halfWidth * (0.80f - 0.40f * diet);
        for (float direction : {-1.0f, 1.0f}) {
            if (resting) {
                DrawCircleV(toWorld(along, direction * across), eyeRadius, dark);
                DrawLineEx(toWorld(along, direction * across - eyeRadius * 0.8f),
                           toWorld(along, direction * across + eyeRadius * 0.8f), eyeRadius * 0.35f, {15, 15, 20, 255});
                continue;
            }
            DrawCircleV(toWorld(along, direction * across), eyeRadius, RAYWHITE);
            DrawCircleV(toWorld(along + eyeRadius * 0.35f, direction * across), eyeRadius * 0.55f, {15, 15, 20, 255});
        }
    }
}

// One line chart of a value over time. If `hasSpread`, faint lines are drawn
// at mean +/- one standard deviation as well.
template <typename GetValue, typename GetSpread>
void drawLinePlot(Rectangle area, const char* title, const std::vector<StatsSample>& samples,
                  GetValue getValue, GetSpread getSpread, bool hasSpread,
                  float minY, float maxY, Color color) {
    DrawRectangleRec(area, kTileColor);
    DrawRectangleLinesEx(area, 1.0f, kBorderColor);

    const float padding = 8.0f;
    const float titleHeight = 22.0f;
    Rectangle plot = {area.x + padding, area.y + titleHeight + padding,
                      area.width - 2 * padding, area.height - titleHeight - 2 * padding};

    float current = samples.empty() ? 0.0f : getValue(samples.back());
    DrawText(TextFormat("%s: %.1f", title, current), static_cast<int>(area.x + padding),
             static_cast<int>(area.y + 6), 18, kTextColor);
    DrawText(TextFormat("%.0f", maxY), static_cast<int>(plot.x + plot.width - 40),
             static_cast<int>(area.y + 8), 14, kDimTextColor);

    if (samples.size() < 2 || maxY <= minY) {
        return;
    }

    auto toPixel = [&](size_t index, float value) {
        float x = plot.x + plot.width * static_cast<float>(index) / static_cast<float>(samples.size() - 1);
        float t = std::clamp((value - minY) / (maxY - minY), 0.0f, 1.0f);
        return Vector2{x, plot.y + plot.height * (1.0f - t)};
    };

    // Draw at most about one point per pixel, so long runs stay fast to draw.
    size_t stride = std::max<size_t>(1, samples.size() / static_cast<size_t>(std::max(1.0f, plot.width)));

    Color spreadColor = Fade(color, 0.35f);
    for (size_t i = stride; i < samples.size(); i += stride) {
        size_t previous = i - stride;
        float a = getValue(samples[previous]);
        float b = getValue(samples[i]);
        if (hasSpread) {
            float sa = getSpread(samples[previous]);
            float sb = getSpread(samples[i]);
            DrawLineV(toPixel(previous, a + sa), toPixel(i, b + sb), spreadColor);
            DrawLineV(toPixel(previous, a - sa), toPixel(i, b - sb), spreadColor);
        }
        DrawLineEx(toPixel(previous, a), toPixel(i, b), 2.0f, color);
    }
}

// How many creatures have each diet right now. A histogram, not a line, because
// a mean would hide the interesting part: two separate groups.
void drawDietHistogram(Rectangle area, const World& world) {
    DrawRectangleRec(area, kTileColor);
    DrawRectangleLinesEx(area, 1.0f, kBorderColor);

    const Config& config = world.config();
    constexpr int kBins = 20;
    int counts[kBins] = {};
    int grazers = 0, hunters = 0;
    for (const Creature& c : world.creatures()) {
        int bin = static_cast<int>(fractionOf(c.genome.diet, config.dietGene) * static_cast<float>(kBins));
        counts[std::min(bin, kBins - 1)]++;
        if (c.genome.diet < config.minDietToHunt) grazers++;
        if (c.genome.diet > config.maxDietToGraze) hunters++;
    }

    const int textX = static_cast<int>(area.x + 8);
    if (!config.dietEnabled) {
        DrawText("diet: off", textX, static_cast<int>(area.y + 6), 18, kDimTextColor);
        return;
    }
    DrawText(TextFormat("grazers %d  hunters %d", grazers, hunters), textX, static_cast<int>(area.y + 6), 18, kTextColor);

    const float bottom = area.y + area.height - 24.0f;
    const float maxHeight = area.height - 58.0f;
    const float barWidth = (area.width - 16.0f) / static_cast<float>(kBins);
    const int largest = std::max(1, *std::max_element(counts, counts + kBins));
    for (int i = 0; i < kBins; ++i) {
        if (counts[i] == 0) continue;
        // Square-root scale: hunters are few, and would be invisible next to the grazers.
        float height = maxHeight * std::sqrt(static_cast<float>(counts[i]) / static_cast<float>(largest));
        float t = static_cast<float>(i) / static_cast<float>(kBins - 1);
        Color color = ColorLerp({110, 200, 110, 255}, {240, 90, 80, 255}, t);
        DrawRectangleRec({area.x + 8.0f + static_cast<float>(i) * barWidth, bottom - height, barWidth - 1.0f, height}, color);
    }
    DrawText("plants", textX, static_cast<int>(bottom + 5), 14, kDimTextColor);
    DrawText("meat", static_cast<int>(area.x + area.width - 8) - MeasureText("meat", 14), static_cast<int>(bottom + 5), 14, kDimTextColor);
}

// Average genes of a population, for the compact tile header.
struct GeneMeans {
    float speed = 0.0f;
    float size = 0.0f;
    float sense = 0.0f;
};

GeneMeans meanGenes(const World& world) {
    GeneMeans means;
    const auto& creatures = world.creatures();
    if (creatures.empty()) return means;
    for (const Creature& c : creatures) {
        means.speed += c.genome.speed;
        means.size += c.genome.size;
        means.sense += c.genome.sense;
    }
    float n = static_cast<float>(creatures.size());
    means.speed /= n;
    means.size /= n;
    means.sense /= n;
    return means;
}

}  // namespace

// ===========================================================================
// Layout
// ===========================================================================

std::vector<Rectangle> Renderer::gridTiles(int tileCount) {
    std::vector<Rectangle> tiles;
    if (tileCount <= 0) return tiles;

    // A near-square grid: 1 -> 1x1, 2 -> 2x1, 3-4 -> 2x2, 5-6 -> 3x2, 7-9 -> 3x3, ...
    int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(tileCount))));
    int rows = (tileCount + columns - 1) / columns;

    float areaX = kTileGap;
    float areaY = kGridBarHeight + kTileGap;
    float areaWidth = static_cast<float>(GetScreenWidth()) - 2 * kTileGap;
    float areaHeight = static_cast<float>(GetScreenHeight()) - kGridBarHeight - 2 * kTileGap;

    float tileWidth = (areaWidth - static_cast<float>(columns - 1) * kTileGap) / static_cast<float>(columns);
    float tileHeight = (areaHeight - static_cast<float>(rows - 1) * kTileGap) / static_cast<float>(rows);

    for (int i = 0; i < tileCount; ++i) {
        int column = i % columns;
        int row = i / columns;
        tiles.push_back({areaX + static_cast<float>(column) * (tileWidth + kTileGap),
                         areaY + static_cast<float>(row) * (tileHeight + kTileGap), tileWidth, tileHeight});
    }
    return tiles;
}

Rectangle Renderer::tileWorldArea(Rectangle tile) {
    const float inset = 4.0f;
    return {tile.x + inset, tile.y + kTileHeaderHeight, tile.width - 2 * inset,
            tile.height - kTileHeaderHeight - inset};
}

Rectangle Renderer::tileCloseButton(Rectangle tile) {
    const float size = 22.0f;
    return {tile.x + tile.width - size - 6.0f, tile.y + 6.0f, size, size};
}

Rectangle Renderer::focusWorldArea() {
    return {0.0f, 0.0f, static_cast<float>(GetScreenWidth()),
            static_cast<float>(GetScreenHeight()) - kPlotPanelHeight};
}

Camera2D Renderer::cameraFor(const World& world, Rectangle area) {
    const Config& config = world.config();
    float zoom = std::min(area.width / config.worldWidth, area.height / config.worldHeight);

    Camera2D camera{};
    camera.zoom = zoom;
    camera.offset = {area.x + (area.width - config.worldWidth * zoom) * 0.5f,
                     area.y + (area.height - config.worldHeight * zoom) * 0.5f};
    camera.target = {0.0f, 0.0f};
    return camera;
}

Camera2D Renderer::focusCamera(const World& world, const ViewState& view) {
    Rectangle area = focusWorldArea();
    Camera2D camera = cameraFor(world, area);
    if (view.zoom <= 1.0f) return camera;

    camera.zoom *= view.zoom;
    camera.offset = {area.x + area.width * 0.5f, area.y + area.height * 0.5f};
    camera.target = view.zoomCenter;
    return camera;
}

// ===========================================================================
// World (shared by tiles and focus mode)
// ===========================================================================

void Renderer::drawWorld(const World& world, Rectangle area, Camera2D camera, bool showVision,
                         int selectedId) const {
    const Config& config = world.config();

    // In a small tile the world is scaled way down. Keep things at least a
    // pixel or so wide on screen, or food would vanish entirely.
    const float onePixel = 1.0f / camera.zoom;
    const float foodRadius = std::max(config.foodRadius, 1.2f * onePixel);

    BeginScissorMode(static_cast<int>(area.x), static_cast<int>(area.y),
                     static_cast<int>(area.width), static_cast<int>(area.height));
    BeginMode2D(camera);

    DrawRectangle(0, 0, static_cast<int>(config.worldWidth), static_cast<int>(config.worldHeight), kWorldBackground);

    for (const Food& food : world.food()) {
        DrawCircleV(toRaylib(food.position), foodRadius, kFoodColor);
    }

    const Creature* selected = nullptr;
    for (const Creature& creature : world.creatures()) {
        Vector2 center = toRaylib(creature.position);
        float radius = std::max(creature.genome.size, 1.5f * onePixel);

        if (showVision) {
            DrawCircleLinesV(center, creature.genome.sense, Fade(WHITE, 0.08f));
        }
        drawCreature(creature, config, world.time(), radius, camera.zoom);

        if (creature.id == selectedId) selected = &creature;
    }

    if (selected != nullptr) {
        Vector2 center = toRaylib(selected->position);
        DrawCircleLinesV(center, selected->genome.sense, Fade(YELLOW, 0.6f));
        DrawCircleLinesV(center, selected->genome.size + 3.0f * onePixel, YELLOW);
    }

    EndMode2D();
    EndScissorMode();
}

// ===========================================================================
// Grid mode
// ===========================================================================

void Renderer::drawGrid(const SimulationList& simulations, bool showAddTile, const ViewState& view) const {
    ClearBackground(kBackground);
    drawGridBar(simulations, view);

    int tileCount = static_cast<int>(simulations.size()) + (showAddTile ? 1 : 0);
    std::vector<Rectangle> tiles = gridTiles(tileCount);

    for (size_t i = 0; i < simulations.size(); ++i) {
        drawTile(*simulations[i], tiles[i]);
    }
    if (showAddTile) {
        drawAddTile(tiles.back());
    }
}

void Renderer::drawGridBar(const SimulationList& simulations, const ViewState& view) const {
    DrawRectangle(0, 0, GetScreenWidth(), static_cast<int>(kGridBarHeight), kPanelColor);

    // All views share one environment, so read it from any of them.
    if (!simulations.empty()) {
        const World& world = simulations.front()->world;
        const Config& config = world.config();
        DrawText(TextFormat("%d views   speed x%g %s   food %.0f/s [UP/DOWN]   predation %s [P]   diets %s [D]   seasons %s [S]",
                            static_cast<int>(simulations.size()), view.speedMultiplier,
                            view.paused ? "(PAUSED)" : "", config.foodSpawnPerSecond,
                            config.predationEnabled ? "ON" : "off", config.dietEnabled ? "ON" : "off",
                            config.seasonsEnabled ? "ON" : "off"),
                 12, 8, 18, kTextColor);
    } else {
        DrawText("No views. Press A or click + to add one.", 12, 8, 18, kTextColor);
    }

    DrawText(TextFormat("click a view: open   x: close   A: add by seed   R: restart all   "
                        "SPACE pause   [ ] speed   %d FPS",
                        GetFPS()),
             12, 32, 16, kDimTextColor);
}

void Renderer::drawTile(const Simulation& simulation, Rectangle tile) const {
    const World& world = simulation.world;

    DrawRectangleRec(tile, kTileColor);

    // Header: seed, time and population; then the mean genes.
    GeneMeans means = meanGenes(world);
    int textX = static_cast<int>(tile.x + 8);
    DrawText(TextFormat("seed %u   t %.0fs   pop %d", world.config().seed, world.time(),
                        static_cast<int>(world.creatures().size())),
             textX, static_cast<int>(tile.y + 5), 16, kTextColor);
    DrawText(TextFormat("speed %.0f   size %.1f   sense %.0f", means.speed, means.size, means.sense),
             textX, static_cast<int>(tile.y + 23), 14, kDimTextColor);

    Rectangle worldArea = tileWorldArea(tile);
    drawWorld(world, worldArea, cameraFor(world, worldArea), false, -1);

    if (world.creatures().empty()) {
        const char* message = "EXTINCT";
        int width = MeasureText(message, 28);
        DrawText(message, static_cast<int>(worldArea.x + (worldArea.width - static_cast<float>(width)) / 2),
                 static_cast<int>(worldArea.y + worldArea.height / 2 - 14), 28, RED);
    }

    // Close button: an "x" that turns red on hover.
    Rectangle close = tileCloseButton(tile);
    bool closeHovered = isHovered(close);
    DrawRectangleRec(close, closeHovered ? Color{200, 60, 60, 255} : Color{45, 50, 62, 255});
    DrawText("x", static_cast<int>(close.x + 7), static_cast<int>(close.y + 2), 18, kTextColor);

    // Hovering anywhere else in the tile highlights it: a click opens it.
    bool tileHovered = isHovered(tile) && !closeHovered;
    DrawRectangleLinesEx(tile, tileHovered ? 2.0f : 1.0f, tileHovered ? kHoverColor : kBorderColor);
}

void Renderer::drawAddTile(Rectangle tile) const {
    bool hovered = isHovered(tile);
    DrawRectangleRec(tile, hovered ? Color{30, 34, 44, 255} : kBackground);
    DrawRectangleLinesEx(tile, hovered ? 2.0f : 1.0f, hovered ? kHoverColor : kBorderColor);

    const char* label = "+ add view (A)";
    int width = MeasureText(label, 24);
    DrawText(label, static_cast<int>(tile.x + (tile.width - static_cast<float>(width)) / 2),
             static_cast<int>(tile.y + tile.height / 2 - 12), 24, hovered ? kHoverColor : kDimTextColor);
}

// ===========================================================================
// Focus mode
// ===========================================================================

void Renderer::drawFocused(const Simulation& simulation, int index, int count, const ViewState& view) const {
    ClearBackground(kBackground);
    drawWorld(simulation.world, focusWorldArea(), focusCamera(simulation.world, view), view.showVision, simulation.selectedId);
    drawFocusHud(simulation, index, count, view);
    drawInspector(simulation);
    drawPlots(simulation);
}

void Renderer::drawFocusHud(const Simulation& simulation, int index, int count, const ViewState& view) const {
    const World& world = simulation.world;
    const Config& config = world.config();
    const WorldCounters& counters = world.counters();

    DrawRectangle(10, 10, 500, 248, kPanelColor);

    int y = 18;
    auto line = [&](const char* text, Color color = kTextColor) {
        DrawText(text, 20, y, 18, color);
        y += 23;
    };

    line(TextFormat("view %d/%d   seed %u   time %.0f s", index + 1, count, config.seed, world.time()));
    line(TextFormat("speed x%g %s   creatures %d   food %d", view.speedMultiplier, view.paused ? "(PAUSED)" : "",
                    static_cast<int>(world.creatures().size()), static_cast<int>(world.food().size())));
    line(TextFormat("food rate %.0f/s [UP/DOWN]   seasons %s [S]", world.currentFoodSpawnRate(),
                    config.seasonsEnabled ? "ON" : "off"));
    line(TextFormat("predation %s [P]   diets %s [D]   (all views)", config.predationEnabled ? "ON" : "off",
                    config.dietEnabled ? "ON" : "off"));
    line(TextFormat("births %lld  starved %lld  eaten %lld", counters.births, counters.starvations,
                    counters.predations));
    line("ESC back to grid   TAB next view   X close view", kDimTextColor);
    line("SPACE pause  [ ] speed  N step  V vision  R restart", kDimTextColor);
    line("click: inspect a creature   scroll: zoom", kDimTextColor);
    line("red rim + fins: hunter   eyes shut: resting after a kill", kDimTextColor);
    line(TextFormat("%d FPS   colour = family (no effect on survival)", GetFPS()), kDimTextColor);

    if (world.creatures().empty()) {
        const char* message = "EXTINCT - press R to restart this seed";
        int width = MeasureText(message, 36);
        Rectangle area = focusWorldArea();
        DrawText(message, static_cast<int>((area.width - static_cast<float>(width)) / 2),
                 static_cast<int>(area.height / 2), 36, RED);
    }
}

void Renderer::drawInspector(const Simulation& simulation) const {
    if (simulation.selectedId < 0) {
        return;
    }

    const World& world = simulation.world;
    const Config& config = world.config();
    const Creature* selected = nullptr;
    for (const Creature& creature : world.creatures()) {
        if (creature.id == simulation.selectedId) {
            selected = &creature;
            break;
        }
    }

    const int width = 300;
    const int x = GetScreenWidth() - width - 10;
    int y = 18;
    DrawRectangle(x, 10, width, 258, kPanelColor);

    auto line = [&](const char* text, Color color = kTextColor) {
        DrawText(text, x + 10, y, 18, color);
        y += 23;
    };

    if (selected == nullptr) {
        line(TextFormat("creature #%d", simulation.selectedId));
        line("has died", RED);
        return;
    }

    const Creature& c = *selected;
    line(TextFormat("creature #%d  (parent #%d)", c.id, c.parentId));
    line(TextFormat("generation %d   children %d", c.generation, c.childrenCount));
    line(TextFormat("age %.1f s%s", c.age, c.digestTimer > 0.0f ? "   (resting)" : c.sprinting ? "   (chasing)" : ""));
    line(TextFormat("energy %.0f / %.0f", c.energy, world.energyCapacity(c)));
    line(TextFormat("cost %.2f energy/s", world.energyCostPerSecond(c)));
    y += 6;
    line("genes", kDimTextColor);
    line(TextFormat("  speed %.1f px/s", c.genome.speed));
    line(TextFormat("  size  %.1f px", c.genome.size));
    line(TextFormat("  sense %.1f px", c.genome.sense));
    line(TextFormat("  diet  %.2f (%s)", c.genome.diet,
                    !config.dietEnabled        ? "off"
                    : !world.canGraze(c)       ? "hunter"
                    : c.genome.diet < config.minDietToHunt ? "grazer"
                                               : "omnivore"));
}

void Renderer::drawPlots(const Simulation& simulation) const {
    const Config& config = simulation.world.config();
    const auto& samples = simulation.history.samples();

    const float panelTop = static_cast<float>(GetScreenHeight()) - kPlotPanelHeight;
    const float gap = 10.0f;
    const float plotWidth = (static_cast<float>(GetScreenWidth()) - 6 * gap) / 5.0f;
    const float plotHeight = kPlotPanelHeight - 2 * gap;

    auto plotArea = [&](int column) {
        return Rectangle{gap + static_cast<float>(column) * (plotWidth + gap), panelTop + gap, plotWidth, plotHeight};
    };
    auto noSpread = [](const StatsSample&) { return 0.0f; };

    // Population: y-axis grows to fit the largest population seen so far.
    float maxPopulation = 10.0f;
    for (const StatsSample& s : samples) {
        maxPopulation = std::max(maxPopulation, static_cast<float>(s.population));
    }
    drawLinePlot(plotArea(0), "population", samples,
                 [](const StatsSample& s) { return static_cast<float>(s.population); }, noSpread, false,
                 0.0f, maxPopulation * 1.1f, {230, 230, 230, 255});

    // Genes: y-axis is the full allowed gene range, so you see true drift, not zoomed noise.
    drawLinePlot(plotArea(1), "speed", samples,
                 [](const StatsSample& s) { return s.speed.mean; },
                 [](const StatsSample& s) { return s.speed.stddev; }, true,
                 config.speedGene.min, config.speedGene.max, {240, 110, 90, 255});
    drawLinePlot(plotArea(2), "size", samples,
                 [](const StatsSample& s) { return s.size.mean; },
                 [](const StatsSample& s) { return s.size.stddev; }, true,
                 config.sizeGene.min, config.sizeGene.max, {110, 170, 240, 255});
    drawLinePlot(plotArea(3), "sense", samples,
                 [](const StatsSample& s) { return s.sense.mean; },
                 [](const StatsSample& s) { return s.sense.stddev; }, true,
                 config.senseGene.min, config.senseGene.max, {230, 200, 90, 255});
    drawDietHistogram(plotArea(4), simulation.world);
}

// ===========================================================================
// "Add a view" prompt
// ===========================================================================

void Renderer::drawSeedPrompt(const std::string& typedSeed) const {
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.6f));

    const int width = 660;
    const int height = 170;
    const int x = (GetScreenWidth() - width) / 2;
    const int y = (GetScreenHeight() - height) / 2;
    DrawRectangle(x, y, width, height, {28, 31, 40, 255});
    DrawRectangleLines(x, y, width, height, kHoverColor);

    DrawText("Add a view", x + 20, y + 18, 24, kTextColor);

    // Text box with a blinking cursor.
    Rectangle box = {static_cast<float>(x + 20), static_cast<float>(y + 60), static_cast<float>(width - 40), 40.0f};
    DrawRectangleRec(box, kBackground);
    DrawRectangleLinesEx(box, 1.0f, kBorderColor);
    bool cursorOn = static_cast<int>(GetTime() * 2.0) % 2 == 0;
    std::string shown = "seed: " + typedSeed + (cursorOn ? "_" : "");
    DrawText(shown.c_str(), static_cast<int>(box.x + 10), static_cast<int>(box.y + 10), 22, kTextColor);

    DrawText("Type digits.  ENTER adds the view (empty = random seed).  ESC cancels.", x + 20, y + 118, 16,
             kDimTextColor);
}
