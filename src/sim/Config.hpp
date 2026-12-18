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

    // ---- Mutation -----------------------------------------------------------
    float mutationChance = 0.3f;     // probability that each gene mutates in a child
    float mutationStrength = 0.05f;  // std-dev of a mutation, as a fraction of the gene's range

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

    // ---- Behaviour ----------------------------------------------------------
    float wanderTurnRate = 2.0f;  // how quickly the heading drifts when wandering (radians/s, roughly)

    // ---- Statistics -----------------------------------------------------------
    float statsIntervalSeconds = 1.0f;  // how often a statistics sample is recorded
};
