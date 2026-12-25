#include "sim/Genome.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampToRange(float value, const GeneRange& range) {
    return std::clamp(value, range.min, range.max);
}

// With probability `mutationChance`, nudge the gene by a normally distributed
// amount. Small changes are common and big jumps are rare, which matches how
// mutations of small effect drive most real evolution.
float mutateGene(float value, const GeneRange& range, const Config& config, Random& rng) {
    if (!rng.chance(config.mutationChance)) {
        return value;
    }
    float stddev = config.mutationStrength * range.width();
    return clampToRange(value + rng.normal(0.0f, stddev), range);
}

float initialGene(const GeneRange& range, const Config& config, Random& rng) {
    float stddev = config.initialGeneJitter * range.width();
    return clampToRange(rng.normal(range.initial, stddev), range);
}

}  // namespace

Genome Genome::makeInitial(const Config& config, Random& rng, Random& colorRng) {
    Genome genome;
    genome.speed = initialGene(config.speedGene, config, rng);
    genome.size = initialGene(config.sizeGene, config, rng);
    genome.sense = initialGene(config.senseGene, config, rng);
    genome.diet = config.dietGene.initial;
    if (config.dietEnabled) {
        float skewed = std::pow(rng.uniform(0.0f, 1.0f), config.founderDietSkew);
        genome.diet = config.dietGene.min + config.dietGene.width() * skewed;
    }
    genome.hue = colorRng.uniform(0.0f, 1.0f);  // every founder starts its own colour family
    return genome;
}

Genome Genome::mutatedCopy(const Config& config, Random& rng, Random& colorRng) const {
    Genome child = *this;
    child.speed = mutateGene(child.speed, config.speedGene, config, rng);
    child.size = mutateGene(child.size, config.sizeGene, config, rng);
    child.sense = mutateGene(child.sense, config.senseGene, config, rng);
    if (config.dietEnabled) {
        child.diet = mutateGene(child.diet, config.dietGene, config, rng);
    }
    // Hue is a circle, so it wraps around instead of stopping at an end.
    child.hue += colorRng.normal(0.0f, config.hueMutationStrength);
    child.hue -= std::floor(child.hue);
    return child;
}
