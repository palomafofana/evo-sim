#include "sim/World.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kPi = 3.14159265358979f;

// Grid cells about half the largest vision radius: a big query touches about
// 5x5 cells, and a small one touches 1 to 4.
constexpr float kGridCellSize = 100.0f;

// Gives the colour generator a different stream from the main one.
constexpr std::uint32_t kColorSeedMask = 0x9E3779B9u;

}  // namespace

World::World(const Config& config)
    : config_(config),
      rng_(config.seed),
      colorRng_(config.seed ^ kColorSeedMask),
      foodGrid_(config.worldWidth, config.worldHeight, kGridCellSize),
      creatureGrid_(config.worldWidth, config.worldHeight, kGridCellSize) {
    reset(config.seed);
}

void World::reset(std::uint32_t seed) {
    config_.seed = seed;
    rng_.reseed(seed);
    colorRng_.reseed(seed ^ kColorSeedMask);

    time_ = 0.0f;
    foodSpawnAccumulator_ = 0.0f;
    nextCreatureId_ = 0;
    counters_ = WorldCounters{};

    // Rebuild the grids in case the world size changed in the config.
    foodGrid_ = SpatialGrid(config_.worldWidth, config_.worldHeight, kGridCellSize);
    creatureGrid_ = SpatialGrid(config_.worldWidth, config_.worldHeight, kGridCellSize);

    food_.clear();
    for (int i = 0; i < config_.initialFood; ++i) {
        food_.push_back(makeRandomFood());
    }

    creatures_.clear();
    newborns_.clear();
    for (int i = 0; i < config_.initialCreatures; ++i) {
        creatures_.push_back(makeInitialCreature());
    }
}

// ---------------------------------------------------------------------------
// The main loop of the ecosystem. Order matters, so here it is in one place:
//   1. new food appears
//   2. spatial grids are rebuilt from current positions
//   3. every creature senses, moves, pays energy, eats, maybe dies or reproduces
//   4. dead things are removed and newborns join the population
// ---------------------------------------------------------------------------
void World::step() {
    spawnFood();
    rebuildSpatialGrids();

    // Index-based loop on purpose: creatures look each other up by index
    // through the grid, so the vector must not change size during this loop.
    // Newborns go into a separate vector, and dead creatures are only flagged.
    for (size_t i = 0; i < creatures_.size(); ++i) {
        if (creatures_[i].alive) {
            updateCreature(i);
        }
    }

    removeDeadAndAddNewborns();
    time_ += config_.dt;
}

void World::updateCreature(size_t index) {
    Creature& creature = creatures_[index];
    creature.sprinting = false;
    creature.digestTimer = std::max(0.0f, creature.digestTimer - config_.dt);
    const bool resting = creature.digestTimer > 0.0f;

    if (!resting) chooseHeading(index);
    moveCreature(creature);

    creature.energy -= energyCostPerSecond(creature) * config_.dt;
    creature.age += config_.dt;

    if (!resting) eat(index);

    if (creature.energy <= 0.0f) {
        creature.alive = false;
        counters_.starvations++;
        return;
    }

    tryReproduce(creature);
}

// ---------------------------------------------------------------------------
// Behaviour. Simple fixed rules; only the *parameters* (speed, sense, size) evolve.
//   1. If a predator is visible, run directly away from the nearest one.
//   2. Otherwise, head for the nearest visible food or prey.
//   3. Otherwise, wander with a randomly drifting heading.
// ---------------------------------------------------------------------------
void World::chooseHeading(size_t index) {
    Creature& self = creatures_[index];
    const float senseSquared = self.genome.sense * self.genome.sense;

    // Nearest threat and nearest prey, from one pass over nearby creatures.
    const Creature* nearestThreat = nullptr;
    float threatDistanceSquared = senseSquared;
    if (config_.dietEnabled) {
        threatDistanceSquared *= config_.noticeThreatFraction * config_.noticeThreatFraction;
    }
    const Creature* nearestPrey = nullptr;
    float preyDistanceSquared = senseSquared;

    if (config_.predationEnabled) {
        creatureGrid_.forEachNear(self.position, self.genome.sense, [&](int otherIndex) {
            if (static_cast<size_t>(otherIndex) == index) return;
            const Creature& other = creatures_[otherIndex];
            if (!other.alive) return;

            float d2 = distanceSquared(self.position, other.position);
            if (canEat(other, self) && d2 < threatDistanceSquared) {
                threatDistanceSquared = d2;
                nearestThreat = &other;
            } else if (canEat(self, other) && d2 < preyDistanceSquared) {
                preyDistanceSquared = d2;
                nearestPrey = &other;
            }
        });
    }

    if (nearestThreat != nullptr) {
        self.heading = angleTowards(nearestThreat->position, self.position);  // away from it
        return;
    }

    const Food* nearestFood = nullptr;
    float foodDistanceSquared = senseSquared;
    if (canGraze(self)) {
        foodGrid_.forEachNear(self.position, self.genome.sense, [&](int foodIndex) {
            const Food& food = food_[foodIndex];
            if (!food.alive) return;
            float d2 = distanceSquared(self.position, food.position);
            if (d2 < foodDistanceSquared) {
                foodDistanceSquared = d2;
                nearestFood = &food;
            }
        });
    }

    // Go for whichever target is closer.
    if (nearestFood != nullptr && foodDistanceSquared <= preyDistanceSquared) {
        self.heading = angleTowards(self.position, nearestFood->position);
    } else if (nearestPrey != nullptr) {
        self.heading = angleTowards(self.position, nearestPrey->position);
        self.sprinting = config_.dietEnabled;
    } else {
        // Random walk on the heading. Scaling the noise by sqrt(dt) keeps the
        // wandering the same if you change the timestep (as in Brownian motion).
        self.heading += rng_.normal(0.0f, config_.wanderTurnRate * std::sqrt(config_.dt));
    }
}

void World::moveCreature(Creature& creature) {
    creature.position += Vec2::fromAngle(creature.heading) * (currentSpeed(creature) * config_.dt);

    // Bounce off the walls by reflecting the heading.
    const float r = creature.genome.size;
    if (creature.position.x < r) {
        creature.position.x = r;
        creature.heading = kPi - creature.heading;
    } else if (creature.position.x > config_.worldWidth - r) {
        creature.position.x = config_.worldWidth - r;
        creature.heading = kPi - creature.heading;
    }
    if (creature.position.y < r) {
        creature.position.y = r;
        creature.heading = -creature.heading;
    } else if (creature.position.y > config_.worldHeight - r) {
        creature.position.y = config_.worldHeight - r;
        creature.heading = -creature.heading;
    }

    // Turn the drawn body smoothly towards the heading, the short way round.
    float turn = std::remainder(creature.heading - creature.facing, 2.0f * kPi);
    creature.facing += turn * std::min(1.0f, 10.0f * config_.dt);
}

void World::eat(size_t index) {
    Creature& self = creatures_[index];

    // Food: eaten when it touches the creature's body.
    if (canGraze(self)) {
        const float reach = self.genome.size + config_.foodRadius;
        const float energyPerFood = config_.foodEnergy * plantDigestion(self);
        foodGrid_.forEachNear(self.position, reach, [&](int foodIndex) {
            Food& food = food_[foodIndex];
            if (food.alive && distanceSquared(self.position, food.position) <= reach * reach) {
                food.alive = false;  // flag it, so no one else can eat it this step
                self.energy += energyPerFood;
            }
        });
    }

    // Prey: eaten when its centre is inside the predator's body. With diets on,
    // the bite also reaches part of the prey's own radius (1 = bodies touching).
    if (config_.predationEnabled) {
        const float bodyRadius = self.genome.size;
        const float meatEfficiency = meatDigestion(self) *
                                     (config_.dietEnabled ? config_.hunterEfficiency : config_.predationEfficiency);
        const float energyPerMass = config_.dietEnabled ? config_.hunterEnergyPerMass : config_.bodyEnergyPerMass;
        const float bitePerPreyRadius = config_.dietEnabled ? config_.biteReach : 0.0f;
        // Look as far as the biggest prey anyone this size could take.
        const float searchRadius = bodyRadius * (1.0f + bitePerPreyRadius / std::min(1.0f, config_.hunterSizeRatio));
        creatureGrid_.forEachNear(self.position, searchRadius, [&](int otherIndex) {
            if (static_cast<size_t>(otherIndex) == index) return;
            Creature& prey = creatures_[otherIndex];
            if (self.digestTimer > 0.0f) return;  // one kill at a time
            if (!prey.alive || !canEat(self, prey)) return;
            const float reach = bodyRadius + bitePerPreyRadius * prey.genome.size;
            if (distanceSquared(self.position, prey.position) <= reach * reach) {
                prey.alive = false;
                counters_.predations++;
                float preyValue = prey.energy + energyPerMass * prey.mass();
                self.energy += meatEfficiency * preyValue;
                if (config_.dietEnabled) self.digestTimer = config_.digestSeconds;
            }
        });
    }

    // You can't store more than your body can hold.
    self.energy = std::min(self.energy, energyCapacity(self));
}

void World::tryReproduce(Creature& parent) {
    if (parent.energy < config_.reproduceAtFraction * energyCapacity(parent)) {
        return;
    }

    Creature child;
    child.id = nextCreatureId_++;
    child.parentId = parent.id;
    child.generation = parent.generation + 1;
    child.genome = parent.genome.mutatedCopy(config_, rng_, colorRng_);
    child.heading = rng_.angle();
    child.facing = child.heading;
    child.position = parent.position + Vec2::fromAngle(child.heading) * parent.genome.size;

    // With diets on, the parent first pays for building the child's body: the same
    // energy a hunter would get out of it. Otherwise bodies would be free food, and
    // hunters could live forever by eating their own newborns.
    if (config_.dietEnabled) {
        const float bodyCost = config_.hunterEnergyPerMass * child.mass();
        if (parent.energy <= bodyCost) return;  // can't afford it; try again next step
        parent.energy -= bodyCost;
    }

    // Split what is left in half.
    parent.energy *= 0.5f;
    child.energy = std::min(parent.energy, energyCapacity(child));
    parent.childrenCount++;

    newborns_.push_back(child);
    counters_.births++;
}

void World::removeDeadAndAddNewborns() {
    std::erase_if(creatures_, [](const Creature& c) { return !c.alive; });
    std::erase_if(food_, [](const Food& f) { return !f.alive; });

    creatures_.insert(creatures_.end(), newborns_.begin(), newborns_.end());
    newborns_.clear();
}

void World::spawnFood() {
    // A spawn rate of 40/s with dt = 1/60 is 0.67 food per step. The
    // accumulator carries the fraction over, so the long-run rate is exact.
    foodSpawnAccumulator_ += currentFoodSpawnRate() * config_.dt;
    while (foodSpawnAccumulator_ >= 1.0f) {
        foodSpawnAccumulator_ -= 1.0f;
        if (static_cast<int>(food_.size()) >= config_.maxFood) {
            foodSpawnAccumulator_ = 0.0f;  // world is full; don't build up a backlog
            break;
        }
        food_.push_back(makeRandomFood());
    }
}

void World::rebuildSpatialGrids() {
    foodGrid_.clear();
    for (size_t i = 0; i < food_.size(); ++i) {
        foodGrid_.insert(static_cast<int>(i), food_[i].position);
    }
    creatureGrid_.clear();
    for (size_t i = 0; i < creatures_.size(); ++i) {
        creatureGrid_.insert(static_cast<int>(i), creatures_[i].position);
    }
}

// ---------------------------------------------------------------------------
// Phenotype rules: the costs and benefits that make each gene a trade-off.
// Without costs, every gene would simply climb to its maximum.
// ---------------------------------------------------------------------------
float World::energyCapacity(const Creature& creature) const {
    return config_.energyCapacityPerMass * creature.mass();
}

float World::currentSpeed(const Creature& creature) const {
    if (creature.digestTimer > 0.0f) return creature.genome.speed * config_.restingSpeedFactor;
    return creature.genome.speed * (creature.sprinting ? config_.sprintFactor : 1.0f);
}

float World::energyCostPerSecond(const Creature& creature) const {
    const float mass = creature.mass();
    const float speed = currentSpeed(creature);

    float basal = config_.basalCost * std::pow(mass, 0.75f);
    float movement = config_.movementCost * mass * speed * speed;
    float sensing = config_.senseCost * creature.genome.sense;
    return basal + movement + sensing;
}

bool World::canEat(const Creature& predator, const Creature& prey) const {
    if (!config_.predationEnabled) return false;

    float sizeRatio = config_.predationSizeRatio;
    if (config_.dietEnabled) {
        const float diet = predator.genome.diet;
        if (diet < config_.minDietToHunt) return false;  // harmless, however big it is

        if (diet - prey.genome.diet < config_.minDietGap) return false;  // hunters leave their own kind alone

        // Meat-eaters have better jaws: the more specialised, the bigger the prey they can take.
        float jaws = (diet - config_.minDietToHunt) / (1.0f - config_.minDietToHunt);
        sizeRatio += (config_.hunterSizeRatio - sizeRatio) * jaws;
    }
    return predator.genome.size >= prey.genome.size * sizeRatio;
}

bool World::canGraze(const Creature& creature) const {
    return !config_.dietEnabled || creature.genome.diet <= config_.maxDietToGraze;
}

float World::plantDigestion(const Creature& creature) const {
    return config_.dietEnabled ? 1.0f - creature.genome.diet : 1.0f;
}

float World::meatDigestion(const Creature& creature) const {
    return config_.dietEnabled ? creature.genome.diet : 1.0f;
}

float World::currentFoodSpawnRate() const {
    if (!config_.seasonsEnabled) {
        return config_.foodSpawnPerSecond;
    }
    float phase = 2.0f * kPi * time_ / config_.seasonPeriodSeconds;
    float multiplier = 1.0f + config_.seasonAmplitude * std::sin(phase);
    return std::max(0.0f, config_.foodSpawnPerSecond * multiplier);
}

Food World::makeRandomFood() {
    Food food;
    food.position = {rng_.uniform(0.0f, config_.worldWidth), rng_.uniform(0.0f, config_.worldHeight)};
    return food;
}

Creature World::makeInitialCreature() {
    Creature creature;
    creature.id = nextCreatureId_++;
    creature.genome = Genome::makeInitial(config_, rng_, colorRng_);
    creature.position = {rng_.uniform(0.0f, config_.worldWidth), rng_.uniform(0.0f, config_.worldHeight)};
    creature.heading = rng_.angle();
    creature.facing = creature.heading;
    creature.energy = config_.startingEnergyFraction * energyCapacity(creature);
    return creature;
}
