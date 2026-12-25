#include "sim/Stats.hpp"

#include <algorithm>
#include <cmath>

namespace {

// Mean and standard deviation of one gene, chosen by `getGene`.
template <typename GetGene>
TraitSummary summarize(const std::vector<Creature>& creatures, GetGene getGene) {
    TraitSummary summary;
    if (creatures.empty()) {
        return summary;
    }

    double sum = 0.0;
    for (const Creature& c : creatures) sum += getGene(c);
    double mean = sum / static_cast<double>(creatures.size());

    double squaredDeviations = 0.0;
    for (const Creature& c : creatures) {
        double d = getGene(c) - mean;
        squaredDeviations += d * d;
    }

    summary.mean = static_cast<float>(mean);
    summary.stddev = static_cast<float>(std::sqrt(squaredDeviations / static_cast<double>(creatures.size())));
    return summary;
}

}  // namespace

StatsSample takeSample(const World& world) {
    const auto& creatures = world.creatures();

    StatsSample sample;
    sample.time = world.time();
    sample.population = static_cast<int>(creatures.size());
    sample.foodCount = static_cast<int>(world.food().size());
    sample.foodSpawnRate = world.currentFoodSpawnRate();
    sample.speed = summarize(creatures, [](const Creature& c) { return c.genome.speed; });
    sample.size = summarize(creatures, [](const Creature& c) { return c.genome.size; });
    sample.sense = summarize(creatures, [](const Creature& c) { return c.genome.sense; });
    sample.diet = summarize(creatures, [](const Creature& c) { return c.genome.diet; });
    sample.counters = world.counters();

    const Config& config = world.config();
    if (config.dietEnabled) {
        for (const Creature& c : creatures) {
            if (c.genome.diet < config.minDietToHunt) sample.grazers++;
            if (c.genome.diet > config.maxDietToGraze) sample.hunters++;
        }
    }

    double generationSum = 0.0;
    for (const Creature& c : creatures) {
        generationSum += c.generation;
        sample.maxGeneration = std::max(sample.maxGeneration, c.generation);
    }
    if (!creatures.empty()) {
        sample.meanGeneration = static_cast<float>(generationSum / static_cast<double>(creatures.size()));
    }
    return sample;
}

void StatsHistory::update(const World& world) {
    if (world.time() >= nextSampleTime_) {
        samples_.push_back(takeSample(world));
        nextSampleTime_ += world.config().statsIntervalSeconds;
    }
}

void StatsHistory::clear() {
    samples_.clear();
    nextSampleTime_ = 0.0f;
}

void StatsHistory::writeCsvHeader(std::ostream& out) {
    out << "time,population,food,food_rate,"
           "speed_mean,speed_sd,size_mean,size_sd,sense_mean,sense_sd,"
           "generation_mean,generation_max,births,starvations,predations,"
           "diet_mean,diet_sd,grazers,hunters\n";
}

void StatsHistory::writeCsvRow(std::ostream& out, const StatsSample& s) {
    out << s.time << ',' << s.population << ',' << s.foodCount << ',' << s.foodSpawnRate << ','
        << s.speed.mean << ',' << s.speed.stddev << ',' << s.size.mean << ',' << s.size.stddev << ','
        << s.sense.mean << ',' << s.sense.stddev << ',' << s.meanGeneration << ',' << s.maxGeneration << ','
        << s.counters.births << ',' << s.counters.starvations << ',' << s.counters.predations << ','
        << s.diet.mean << ',' << s.diet.stddev << ',' << s.grazers << ',' << s.hunters << '\n';
}
