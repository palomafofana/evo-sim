#include "sim/Genome.hpp"

#include <algorithm>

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

Genome Genome::makeInitial(const Config& config, Random& rng) {
    Genome genome;
    genome.speed = initialGene(config.speedGene, config, rng);
    genome.size = initialGene(config.sizeGene, config, rng);
    genome.sense = initialGene(config.senseGene, config, rng);
    return genome;
}

Genome Genome::mutatedCopy(const Config& config, Random& rng) const {
    Genome child = *this;
    child.speed = mutateGene(child.speed, config.speedGene, config, rng);
    child.size = mutateGene(child.size, config.sizeGene, config, rng);
    child.sense = mutateGene(child.sense, config.senseGene, config, rng);
    return child;
}
