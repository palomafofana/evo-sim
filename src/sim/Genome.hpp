#pragma once

#include "core/Random.hpp"
#include "sim/Config.hpp"

// The heritable part of a creature: a handful of numbers.
//
// A genome is plain data. It knows how to make a random starting genome and
// how to produce a mutated copy of itself for a child. It does NOT know
// anything about energy or movement. Those are the World's rules for how a
// genome turns into a body (the "phenotype").
struct Genome {
    float speed = 0.0f;  // px per second
    float size = 0.0f;   // body radius in px
    float sense = 0.0f;  // vision radius in px
    float diet = 0.0f;   // 0 = plant-eater, 1 = meat-eater
    float hue = 0.0f;    // body colour, 0..1 around the colour wheel; no effect on survival

    // A starting genome near each gene's `initial` value, with a little variation
    // so selection has differences to act on from the very first generation.
    //
    // The hue draws from its own generator, `colorRng`. That way the colour gene
    // is truly neutral: it can't even change a run by using up random numbers.
    static Genome makeInitial(const Config& config, Random& rng, Random& colorRng);

    // A copy of this genome with random mutations, used for a child.
    // Reproduction is asexual in Stage 2 (the child has one parent).
    Genome mutatedCopy(const Config& config, Random& rng, Random& colorRng) const;
};
