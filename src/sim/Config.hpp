#pragma once

#include <cstdint>

// Every tunable number in the ecosystem lives here, in one place.
//
// When you run experiments ("what happens if food is scarce?"), you change
// values in this struct, either in code or via evolab's command-line flags.
// No magic numbers are scattered through the simulation logic.

// The allowed range for one gene. Mutation can never push a gene outside it.
struct GeneRange {
    float min;
    float max;
    float initial;  // value the starting population is centred on

    float width() const { return max - min; }
};

struct Config {
    // ---- World --------------------------------------------------------------
    float worldWidth = 1600.0f;
    float worldHeight = 900.0f;
    float dt = 1.0f / 60.0f;  // seconds of simulated time per step (fixed timestep)
    std::uint32_t seed = 42;

    // ---- Starting population -----------------------------------------------
    int initialCreatures = 150;
    float initialGeneJitter = 0.05f;  // starting genes vary by this fraction of each range

    // ---- Genes (units: speed in px/s, size = body radius in px, sense = vision radius in px)
    GeneRange speedGene{10.0f, 200.0f, 60.0f};
    GeneRange sizeGene{3.0f, 16.0f, 6.0f};
    GeneRange senseGene{10.0f, 200.0f, 60.0f};
    // Diet: 0 = pure plant-eater, 1 = pure meat-eater. Unlike the other genes, founders
    // cover the whole range, so every way of life gets a try. The skew makes most of them
    // plant-eaters (1 = even spread, higher = fewer hunters), as in a real food chain.
    GeneRange dietGene{0.0f, 1.0f, 0.5f};
    float founderDietSkew = 8.0f;

    // ---- Mutation -----------------------------------------------------------
    float mutationChance = 0.3f;     // probability that each gene mutates in a child
    float mutationStrength = 0.05f;  // std-dev of a mutation, as a fraction of the gene's range

    // The colour gene has no effect on survival. Every child's hue drifts slightly,
    // so relatives look alike and you can watch families spread or die out.
    float hueMutationStrength = 0.012f;  // std-dev, as a fraction of the colour wheel

    // ---- Food ---------------------------------------------------------------
    int initialFood = 400;
    int maxFood = 2000;
    float foodSpawnPerSecond = 40.0f;
    float foodEnergy = 25.0f;
    float foodRadius = 2.5f;

    // Seasons: food spawn rate oscillates as a sine wave, to test adaptation to change.
    bool seasonsEnabled = false;
    float seasonPeriodSeconds = 120.0f;
    float seasonAmplitude = 0.8f;  // 0.8 => rate swings between 20% and 180% of normal

    // ---- Energy model ------------------------------------------------------
    // Body mass is the area of the disc (proportional to size^2) because the world is 2D.
    // Cost per second = basal + movement + sensing, where
    //   basal    = basalCost    * mass^0.75        (Kleiber's law from real biology)
    //   movement = movementCost * mass * speed^2   (like kinetic energy: fast and heavy is expensive)
    //   sensing  = senseCost    * sense            (bigger vision costs more "brain")
    float basalCost = 0.05f;
    float movementCost = 0.00001f;
    float senseCost = 0.01f;

    float energyCapacityPerMass = 5.0f;  // bigger bodies can store more energy
    float reproduceAtFraction = 0.8f;    // reproduce when energy >= this fraction of capacity
    float startingEnergyFraction = 0.5f; // initial creatures start this full

    // ---- Predation ----------------------------------------------------------
    bool predationEnabled = true;
    float predationSizeRatio = 1.3f;   // can eat creatures at least this many times smaller (by size)
    float bodyEnergyPerMass = 1.0f;    // energy contained in a body, besides its stored energy
    float predationEfficiency = 0.6f;  // fraction of the prey's energy the predator actually gets

    // ---- Diet ---------------------------------------------------------------
    // A gut that is good at plants is bad at meat, and the other way round:
    // a creature gets (1 - diet) of a plant's energy and `diet` of a meal of meat.
    bool dietEnabled = true;       // off = everyone eats everything at full value
    float minDietToHunt = 0.3f;    // below this, a creature never attacks others
    float maxDietToGraze = 0.7f;   // above this, a creature ignores plants
    float minDietGap = 0.3f;       // prey must be at least this much more plant-eating than its hunter

    // Hunting with diets on. These were tuned over several seeds so that grazers and
    // hunters usually coexist. Without the sprint, grazers evolve to outrun hunters;
    // without the long recovery, hunters eat everything and then starve.
    float hunterSizeRatio = 0.7f;       // size ratio a pure meat-eater needs (blends from predationSizeRatio)
    float hunterEfficiency = 0.9f;      // used instead of predationEfficiency
    float hunterEnergyPerMass = 2.5f;   // used instead of bodyEnergyPerMass; also what a child's body costs
    float sprintFactor = 3.2f;          // speed boost while chasing prey (movement cost grows with its square)
    float recoverySeconds = 18.0f;      // after a kill, a hunter is slower and does not hunt for this long
    float recoverySpeedFactor = 0.3f;   // its speed during that time, as a fraction of normal
    float noticeThreatFraction = 0.3f;  // hunters stalk: prey notice them only within this fraction of `sense`
    float biteReach = 1.0f;             // extra bite range, as a fraction of the prey's radius

    // ---- Behaviour ----------------------------------------------------------
    float wanderTurnRate = 2.0f;  // how quickly the heading drifts when wandering (radians/s, roughly)

    // ---- Statistics -----------------------------------------------------------
    float statsIntervalSeconds = 1.0f;  // how often a statistics sample is recorded
};
