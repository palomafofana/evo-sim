#pragma once

#include "core/Random.hpp"
#include "sim/Config.hpp"

// The heritable part of a creature: three numbers.
//
// A genome is plain data. It knows how to make a random starting genome and
// how to produce a mutated copy of itself for a child. It does NOT know
// anything about energy or movement. Those are the World's rules for how a
// genome turns into a body (the "phenotype").
struct Genome {
    float speed = 0.0f;  // px per second
    float size = 0.0f;   // body radius in px
    float sense = 0.0f;  // vision radius in px

    // A starting genome near each gene's `initial` value, with a little variation
    // so selection has differences to act on from the very first generation.
    static Genome makeInitial(const Config& config, Random& rng);

    // A copy of this genome with random mutations, used for a child.
    // Reproduction is asexual in Stage 2 (the child has one parent).
    Genome mutatedCopy(const Config& config, Random& rng) const;
};
