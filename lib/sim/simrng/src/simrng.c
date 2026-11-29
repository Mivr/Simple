#include "lib/sim/simrng/simrng.h"

static uint64_t mix(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

static uint64_t splitmix_next(uint64_t *x) {
    *x += 0x9E3779B97F4A7C15ull;
    return mix(*x);
}

static uint64_t rotl(uint64_t v, unsigned k) {
    return (v << k) | (v >> (64u - k));
}

void simrng_seed(simrng_t *r, uint64_t seed) {
    if (r == NULL) {
        return;
    }
    uint64_t x = seed;
    for (unsigned i = 0; i < 4; i++) {
        r->s[i] = splitmix_next(&x);
    }
}

uint64_t simrng_u64(simrng_t *r) {
    if (r == NULL) {
        return 0;
    }
    uint64_t *s = r->s;
    uint64_t result = rotl(s[1] * 5u, 7) * 9u;
    uint64_t t = s[1] << 17;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl(s[3], 45);
    return result;
}

void simrng_split(const simrng_t *parent, uint64_t label, simrng_t *child) {
    if (parent == NULL || child == NULL) {
        return;
    }
    uint64_t h = label;
    for (unsigned i = 0; i < 4; i++) {
        h = mix(h ^ parent->s[i]);
    }
    simrng_seed(child, h);
}

uint64_t simrng_below(simrng_t *r, uint64_t n) {
    if (r == NULL || n <= 1) {
        return 0;
    }
    uint64_t lim = (UINT64_MAX - n + 1u) % n;
    uint64_t x = simrng_u64(r);
    while (x < lim) {
        x = simrng_u64(r);
    }
    return x % n;
}

static ports_random_err_t port_fill(void *ctx, void *buf, size_t len) {
    simrng_t *r = ctx;
    if (r == NULL) {
        return PORTS_RANDOM_E_FAIL;
    }
    if (len == 0) {
        return PORTS_RANDOM_OK;
    }
    if (buf == NULL) {
        return PORTS_RANDOM_E_ARG;
    }
    uint8_t *out = buf;
    size_t i = 0;
    while (i < len) {
        uint64_t v = simrng_u64(r);
        for (unsigned b = 0; b < 8 && i < len; b++) {
            out[i++] = (uint8_t)(v >> (8u * b));
        }
    }
    return PORTS_RANDOM_OK;
}

static const ports_random_ops_t k_ops = {port_fill};

ports_random_t simrng_port(simrng_t *r) {
    ports_random_t p = {&k_ops, r};
    return p;
}
