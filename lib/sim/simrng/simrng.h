/* lib/sim/simrng/simrng.h: seeded, reproducible randomness for simulations: splitmix64 seeding into
 * xoshiro256**, per-consumer stream splitting, unbiased bounded integers, and a ports_random_t adapter.
 * NOT cryptographic: never use it in production wiring (ports.h allows seeded fakes in simulation only).
 *
 * Level L3. Deps: ports (and core). Inline state, 32 bytes. O(1) per output, O(1) amortised for
 * simrng_below. Not thread-safe. Reuse: simnet, simhost and every test that needs "random".
 *
 * ---- Algorithms (exact; the output sequence for a seed is part of the contract) -----------------------------
 * splitmix64 (Sebastiano Vigna, public domain, https://prng.di.unimi.it/splitmix64.c), on a 64-bit counter x:
 *     x += 0x9E3779B97F4A7C15;  z = x;
 *     z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9;
 *     z = (z ^ (z >> 27)) * 0x94D049BB133111EB;
 *     return z ^ (z >> 31);                                  (all arithmetic modulo 2^64)
 * xoshiro256** 1.0 (Blackman and Vigna, public domain, https://prng.di.unimi.it/xoshiro256starstar.c):
 *     result = rotl(s[1] * 5, 7) * 9;  t = s[1] << 17;
 *     s[2] ^= s[0];  s[3] ^= s[1];  s[1] ^= s[2];  s[0] ^= s[3];
 *     s[2] ^= t;  s[3] = rotl(s[3], 45);  return result;
 * simrng_seed(r, seed): x := seed; r->s[0..3] := four successive splitmix64 outputs, in that order.
 * simrng_u64(r): one xoshiro256** step on r->s, returning `result`.
 *
 * ---- Streams ----------------------------------------------------------------------------------------------
 * simrng_split(parent, label, child): derives an independent generator for one consumer. It does NOT advance
 * or change the parent. With p = parent->s[0..3] at that moment, and mix(z) the splitmix64 finaliser (the
 * three lines after `z = x` above):
 *     h := label;  for i = 0..3: h := mix(h ^ p[i]);   then simrng_seed(child, h).
 * So a child is a pure function of (parent state, label). For a fixed parent state, distinct labels give
 * distinct child seeds (mix is a bijection), hence different streams. Splitting the same parent state with the
 * same label always gives the same child. Therefore: if the host creates a parent, then splits one child per
 * consumer, adding or removing another consumer's split changes no other child's stream, as long as the parent
 * is not drawn from in between. parent == child (the same object) is allowed: the child replaces the parent.
 * Labels are chosen by the host; any uint64_t is valid, including 0.
 *
 * ---- Bounded values ---------------------------------------------------------------------------------------
 * simrng_below(r, n): a uniform value in [0, n) by rejection:
 *     n <= 1 returns 0 and consumes NO output.
 *     otherwise  lim := (2^64 - n) % n  (that is, 2^64 mod n);  draw x := simrng_u64(r) until x >= lim;
 *     return x % n.
 * Every value in [0, n) has exactly the same number of accepted x, so there is no modulo bias. The number of
 * draws is at least 1; for n a power of two it is exactly 1 (lim == 0).
 *
 * ---- Port -------------------------------------------------------------------------------------------------
 * simrng_port(r) returns a ports_random_t over static const ops with ctx == r. fill(buf, len) writes exactly
 * len bytes: the bytes are the concatenation of successive simrng_u64 outputs, each written least significant
 * byte first (little-endian, regardless of host); if len is not a multiple of 8 the last output is
 * still drawn whole and only its low (len % 8) bytes are used (the rest is discarded). len == 0 draws nothing.
 * Hence fill(16) equals fill(8) twice, but fill(3) then fill(5) uses two outputs, not one.
 * fill returns PORTS_RANDOM_OK, except: ctx == NULL gives PORTS_RANDOM_E_FAIL (nothing written); buf == NULL
 * with len > 0 gives PORTS_RANDOM_E_ARG (nothing written, nothing drawn); len == 0 with a valid ctx is OK for
 * any buf. It never returns E_FAIL for a seeded generator.
 *
 * ---- NULL and state ----------------------------------------------------------------------------------------
 * simrng_seed(NULL, ...) does nothing. simrng_u64(NULL) and simrng_below(NULL, n) return 0. simrng_split does
 * nothing if parent or child is NULL (child unchanged). simrng_port(NULL) returns a port with valid ops and
 * ctx == NULL.
 * The state words `s` are public so a host can save, restore or compare a stream (copying the struct also
 * copies the stream). All-zero state is not a valid xoshiro256** state; behaviour of a generator that was
 * never seeded (or was set to all zero) is unspecified.
 */
#ifndef SIMRNG_H
#define SIMRNG_H

#include <stdint.h>

#include "lib/base/ports/ports.h"

typedef struct simrng_t {
    uint64_t s[4]; /* xoshiro256** state */
} simrng_t;

void simrng_seed(simrng_t *r, uint64_t seed);
uint64_t simrng_u64(simrng_t *r);
void simrng_split(const simrng_t *parent, uint64_t label, simrng_t *child);
uint64_t simrng_below(simrng_t *r, uint64_t n);
ports_random_t simrng_port(simrng_t *r);

#endif
