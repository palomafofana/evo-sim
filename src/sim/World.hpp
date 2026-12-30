#pragma once

#include <cstdint>
#include <vector>

#include "core/Random.hpp"
#include "sim/Config.hpp"
#include "sim/Entities.hpp"
#include "sim/SpatialGrid.hpp"

// Running totals for the whole run. Useful for explaining *why* a population
// changed: did creatures starve, or were they eaten?
struct WorldCounters {
    long long births = 0;
    long long starvations = 0;
    long long predations = 0;
};

// The ecosystem: owns all creatures and food, and advances them through time.
//
// Natural selection is never coded explicitly here. There is no fitness
// function. Creatures that collect energy faster than they spend it reproduce
// more, so their genes become more common. That is the whole mechanism.
class World {
public:
    explicit World(const Config& config);

    // Start over with a fresh population, using the current config and the given seed.
    void reset(std::uint32_t seed);

    // Advance the simulation by one fixed timestep (config.dt seconds).
    void step();

    const std::vector<Creature>& creatures() const { return creatures_; }
    const std::vector<Food>& food() const { return food_; }
    float time() const { return time_; }
    const WorldCounters& counters() const { return counters_; }

    // The config can be changed while running (e.g. food rate, predation on/off)
    // so you can change the environment and watch the population respond.
    Config& config() { return config_; }
    const Config& config() const { return config_; }

    // ---- How a genome becomes a body (the phenotype rules) ----
    float energyCapacity(const Creature& creature) const;
    float energyCostPerSecond(const Creature& creature) const;
    bool canEat(const Creature& predator, const Creature& prey) const;
    bool canGraze(const Creature& creature) const;         // does it bother with plants?
    float plantDigestion(const Creature& creature) const;  // fraction of a plant's energy it gets
    float meatDigestion(const Creature& creature) const;   // same for meat
    float currentSpeed(const Creature& creature) const;    // includes sprinting and recovery
    float currentFoodSpawnRate() const;  // includes the seasonal swing, if enabled

private:
    void spawnFood();
    void rebuildSpatialGrids();
    void updateCreature(size_t index);
    void chooseHeading(size_t index);
    void moveCreature(Creature& creature);
    void eat(size_t index);
    void tryReproduce(Creature& parent);
    void removeDeadAndAddNewborns();

    Food makeRandomFood();
    Creature makeInitialCreature();

    Config config_;
    Random rng_;
    Random colorRng_;  // only for the colour gene, so colours never affect a run

    float time_ = 0.0f;
    float foodSpawnAccumulator_ = 0.0f;  // fractional food items carried over between steps
    int nextCreatureId_ = 0;
    WorldCounters counters_;

    std::vector<Creature> creatures_;
    std::vector<Creature> newborns_;  // added after the step, so indices stay valid during it
    std::vector<Food> food_;

    SpatialGrid foodGrid_;
    SpatialGrid creatureGrid_;
};
