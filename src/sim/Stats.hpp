#pragma once

#include <ostream>
#include <vector>

#include "sim/World.hpp"

// Mean and spread of one trait across the population.
// The spread (standard deviation) shows the genetic variation that selection
// works on. If it collapses towards zero, the population has converged.
struct TraitSummary {
    float mean = 0.0f;
    float stddev = 0.0f;
};

// One snapshot of the population at a point in time.
struct StatsSample {
    float time = 0.0f;
    int population = 0;
    int foodCount = 0;
    float foodSpawnRate = 0.0f;
    TraitSummary speed;
    TraitSummary size;
    TraitSummary sense;
    TraitSummary diet;
    int grazers = 0;  // eat only plants
    int hunters = 0;  // eat only meat (everyone else is an omnivore)
    float meanGeneration = 0.0f;
    int maxGeneration = 0;
    WorldCounters counters;
};

StatsSample takeSample(const World& world);

// Records a sample every config.statsIntervalSeconds of simulated time.
// The GUI plots this history, and evolab writes it to CSV.
class StatsHistory {
public:
    // Call once after every world.step(); it decides whether a sample is due.
    void update(const World& world);
    void clear();

    const std::vector<StatsSample>& samples() const { return samples_; }

    static void writeCsvHeader(std::ostream& out);
    static void writeCsvRow(std::ostream& out, const StatsSample& sample);

private:
    std::vector<StatsSample> samples_;
    float nextSampleTime_ = 0.0f;
};
