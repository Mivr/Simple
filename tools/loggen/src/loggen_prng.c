#include "tools/loggen/src/loggen_internal.h"

static const uint64_t mix_gamma = 0x9E3779B97F4A7C15ull;
static const uint64_t mix_first = 0xBF58476D1CE4E5B9ull;
static const uint64_t mix_second = 0x94D049BB133111EBull;
enum { MIX_FIRST_SHIFT = 30, MIX_SECOND_SHIFT = 27, MIX_LAST_SHIFT = 31 };

uint64_t loggen_mix(uint64_t seed, uint64_t value) {
    uint64_t state = seed + mix_gamma * (value + 1u);
    state = (state ^ (state >> MIX_FIRST_SHIFT)) * mix_first;
    state = (state ^ (state >> MIX_SECOND_SHIFT)) * mix_second;
    return state ^ (state >> MIX_LAST_SHIFT);
}

uint64_t loggen_random(loggen_t *gen) {
    gen->random = gen->random + mix_gamma;
    return loggen_mix(gen->random, 0);
}

uint32_t loggen_random_below(loggen_t *gen, uint32_t bound) {
    uint64_t below = bound == 0 ? 1u : bound;
    uint64_t chosen = loggen_random(gen) % below;
    uint32_t result = 0;
    while (result < chosen) {
        result++;
    }
    return result;
}
