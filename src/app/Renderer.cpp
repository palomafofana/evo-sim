#include "app/Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

// Height of the statistics panel along the bottom of the window.
constexpr int kPlotPanelHeight = 210;

const Color kBackground = {18, 20, 26, 255};
const Color kWorldBackground = {30, 34, 44, 255};
const Color kFoodColor = {110, 200, 110, 255};
const Color kPanelColor = {12, 14, 18, 220};
const Color kTextColor = {225, 228, 235, 255};
const Color kDimTextColor = {150, 155, 170, 255};

Vector2 toRaylib(Vec2 v) { return {v.x, v.y}; }

// Creature colour encodes its speed gene: slow = blue, through purple, fast = red.
// You can then see selection happening by watching the colours shift.
// The hue goes the "long way" from blue to red via purple, so creatures are
// never green and can't be confused with food.
Color colorForCreature(const Creature& creature, const Config& config) {
    float t = std::clamp((creature.genome.speed - config.speedGene.min) / config.speedGene.width(), 0.0f, 1.0f);
    float hue = std::fmod(210.0f + 150.0f * t, 360.0f);  // 210 = blue, 285 = purple, 360 = red
    return ColorFromHSV(hue, 0.7f, 0.95f);
}

// One line chart of a value over time. `getValue` picks the value out of a sample.
// If `getSpread` is given, faint lines are drawn at mean +/- one standard deviation.
template <typename GetValue, typename GetSpread>
void drawLinePlot(Rectangle area, const char* title, const std::vector<StatsSample>& samples,
                  GetValue getValue, GetSpread getSpread, bool hasSpread,
                  float minY, float maxY, Color color) {
    DrawRectangleRec(area, {24, 27, 34, 255});
    DrawRectangleLinesEx(area, 1.0f, {60, 65, 78, 255});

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

    // Map a (sample index, value) pair to a pixel position inside the plot.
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

}  // namespace

// ---------------------------------------------------------------------------
// Camera: fit the whole world into the area above the plot panel, centred.
// ---------------------------------------------------------------------------
Camera2D Renderer::makeCamera(const World& world) const {
    const Config& config = world.config();
    float areaWidth = static_cast<float>(GetScreenWidth());
    float areaHeight = static_cast<float>(GetScreenHeight() - kPlotPanelHeight);

    float zoom = std::min(areaWidth / config.worldWidth, areaHeight / config.worldHeight);

    Camera2D camera{};
    camera.zoom = zoom;
    camera.offset = {(areaWidth - config.worldWidth * zoom) * 0.5f,
                     (areaHeight - config.worldHeight * zoom) * 0.5f};
    camera.target = {0.0f, 0.0f};
    return camera;
}

Vector2 Renderer::screenToWorld(Vector2 screenPosition, const World& world) const {
    return GetScreenToWorld2D(screenPosition, makeCamera(world));
}

float Renderer::worldUnitsPerPixel(const World& world) const {
    return 1.0f / makeCamera(world).zoom;
}

void Renderer::draw(const World& world, const StatsHistory& history, const ViewState& view) const {
    ClearBackground(kBackground);

    BeginMode2D(makeCamera(world));
    drawWorld(world, view);
    EndMode2D();

    drawHud(world, view);
    drawSelectedCreature(world, view);
    drawPlots(world, history);
}

void Renderer::drawWorld(const World& world, const ViewState& view) const {
    const Config& config = world.config();
    DrawRectangle(0, 0, static_cast<int>(config.worldWidth), static_cast<int>(config.worldHeight), kWorldBackground);

    for (const Food& food : world.food()) {
        DrawCircleV(toRaylib(food.position), config.foodRadius, kFoodColor);
    }

    for (const Creature& creature : world.creatures()) {
        Vector2 center = toRaylib(creature.position);
        float radius = creature.genome.size;

        if (view.showVision) {
            DrawCircleLinesV(center, creature.genome.sense, Fade(WHITE, 0.08f));
        }

        DrawCircleV(center, radius, colorForCreature(creature, config));

        // A short line shows which way the creature is heading.
        Vec2 nose = creature.position + Vec2::fromAngle(creature.heading) * radius;
        DrawLineV(center, toRaylib(nose), {20, 20, 20, 255});
    }

    // Highlight the selected creature on top of everything else.
    for (const Creature& creature : world.creatures()) {
        if (creature.id == view.selectedId) {
            Vector2 center = toRaylib(creature.position);
            DrawCircleLinesV(center, creature.genome.sense, Fade(YELLOW, 0.6f));
            DrawCircleLinesV(center, creature.genome.size + 3.0f, YELLOW);
            break;
        }
    }
}

void Renderer::drawHud(const World& world, const ViewState& view) const {
    const Config& config = world.config();
    const WorldCounters& counters = world.counters();

    DrawRectangle(10, 10, 470, 200, kPanelColor);

    int y = 18;
    auto line = [&](const char* text, Color color = kTextColor) {
        DrawText(text, 20, y, 18, color);
        y += 23;
    };

    line(TextFormat("time %.0f s   speed x%g %s   seed %u", world.time(), view.speedMultiplier,
                    view.paused ? "(PAUSED)" : "", config.seed));
    line(TextFormat("creatures %d   food %d", static_cast<int>(world.creatures().size()),
                    static_cast<int>(world.food().size())));
    line(TextFormat("food rate %.0f/s [UP/DOWN]   seasons %s [S]", world.currentFoodSpawnRate(),
                    config.seasonsEnabled ? "ON" : "off"));
    line(TextFormat("predation %s [P]", config.predationEnabled ? "ON" : "off"));
    line(TextFormat("births %lld  starved %lld  eaten %lld", counters.births, counters.starvations,
                    counters.predations));
    line("SPACE pause  [ ] speed  N step  V vision", kDimTextColor);
    line("R reset  click: inspect a creature", kDimTextColor);
    line(TextFormat("%d FPS   colour = speed (blue slow, red fast)", GetFPS()), kDimTextColor);

    if (world.creatures().empty()) {
        const char* message = "EXTINCT - press R to restart";
        int width = MeasureText(message, 40);
        DrawText(message, (GetScreenWidth() - width) / 2, (GetScreenHeight() - kPlotPanelHeight) / 2, 40, RED);
    }
}

void Renderer::drawSelectedCreature(const World& world, const ViewState& view) const {
    if (view.selectedId < 0) {
        return;
    }

    const Creature* selected = nullptr;
    for (const Creature& creature : world.creatures()) {
        if (creature.id == view.selectedId) {
            selected = &creature;
            break;
        }
    }

    const int width = 300;
    const int x = GetScreenWidth() - width - 10;
    int y = 18;
    DrawRectangle(x, 10, width, 235, kPanelColor);

    auto line = [&](const char* text, Color color = kTextColor) {
        DrawText(text, x + 10, y, 18, color);
        y += 23;
    };

    if (selected == nullptr) {
        line(TextFormat("creature #%d", view.selectedId));
        line("has died", RED);
        return;
    }

    const Creature& c = *selected;
    line(TextFormat("creature #%d  (parent #%d)", c.id, c.parentId));
    line(TextFormat("generation %d   children %d", c.generation, c.childrenCount));
    line(TextFormat("age %.1f s", c.age));
    line(TextFormat("energy %.0f / %.0f", c.energy, world.energyCapacity(c)));
    line(TextFormat("cost %.2f energy/s", world.energyCostPerSecond(c)));
    y += 6;
    line("genes", kDimTextColor);
    line(TextFormat("  speed %.1f px/s", c.genome.speed));
    line(TextFormat("  size  %.1f px", c.genome.size));
    line(TextFormat("  sense %.1f px", c.genome.sense));
}

void Renderer::drawPlots(const World& world, const StatsHistory& history) const {
    const Config& config = world.config();
    const auto& samples = history.samples();

    const float panelTop = static_cast<float>(GetScreenHeight() - kPlotPanelHeight);
    const float gap = 10.0f;
    const float plotWidth = (static_cast<float>(GetScreenWidth()) - 5 * gap) / 4.0f;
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
}
