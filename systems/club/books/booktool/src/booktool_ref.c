#include <string.h>

#include "systems/club/books/booktool/src/booktool_internal.h"

enum {
    SHA_BLOCK_BYTES = 64,
    SHA_ROUNDS = 64,
    SHA_STATE_WORDS = 8,
    SHA_DIGEST_BYTES = 32,
    BITS_PER_BYTE = 8,
    LENGTH_BYTES = 8,
    WORD_BYTES = 4
};

_Static_assert(BANKBOOK_REF_TEXT_MAX < SHA_BLOCK_BYTES - LENGTH_BYTES, "a derived id is hashed in one block");

static const uint32_t round_constants[SHA_ROUNDS] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

static const uint32_t initial_state[SHA_STATE_WORDS] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                                        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};

static uint32_t rotate(uint32_t value, unsigned bits) {
    return (value >> bits) | (value << (32u - bits));
}

static uint32_t word_at(const uint8_t *bytes) {
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | (uint32_t)bytes[3];
}

static void expand(const uint8_t block[SHA_BLOCK_BYTES], uint32_t schedule[SHA_ROUNDS]) {
    size_t round;
    for (round = 0; round < 16u; round++) schedule[round] = word_at(block + round * WORD_BYTES);
    for (round = 16u; round < SHA_ROUNDS; round++) {
        uint32_t early = schedule[round - 15u], late = schedule[round - 2u];
        uint32_t small0 = rotate(early, 7) ^ rotate(early, 18) ^ (early >> 3);
        uint32_t small1 = rotate(late, 17) ^ rotate(late, 19) ^ (late >> 10);
        schedule[round] = schedule[round - 16u] + small0 + schedule[round - 7u] + small1;
    }
}

static void mix(uint32_t work[SHA_STATE_WORDS], uint32_t constant, uint32_t scheduled) {
    uint32_t big1 = rotate(work[4], 6) ^ rotate(work[4], 11) ^ rotate(work[4], 25);
    uint32_t choose = (work[4] & work[5]) ^ (~work[4] & work[6]);
    uint32_t first = work[7] + big1 + choose + constant + scheduled;
    uint32_t big0 = rotate(work[0], 2) ^ rotate(work[0], 13) ^ rotate(work[0], 22);
    uint32_t majority = (work[0] & work[1]) ^ (work[0] & work[2]) ^ (work[1] & work[2]);
    memmove(&work[1], &work[0], 7u * sizeof work[0]);
    work[4] += first;
    work[0] = first + big0 + majority;
}

static void compress(uint32_t state[SHA_STATE_WORDS], const uint8_t block[SHA_BLOCK_BYTES]) {
    uint32_t schedule[SHA_ROUNDS], work[SHA_STATE_WORDS];
    size_t round;
    expand(block, schedule);
    memcpy(work, state, sizeof work);
    for (round = 0; round < SHA_ROUNDS; round++) mix(work, round_constants[round], schedule[round]);
    for (round = 0; round < SHA_STATE_WORDS; round++) state[round] += work[round];
}

static void put_length(uint8_t block[SHA_BLOCK_BYTES], uint64_t bits) {
    size_t position;
    for (position = 0; position < LENGTH_BYTES; position++) {
        block[SHA_BLOCK_BYTES - 1u - position] = (uint8_t)(bits >> (BITS_PER_BYTE * position));
    }
}

static void digest(core_str_t text, uint8_t out[SHA_DIGEST_BYTES]) {
    uint32_t state[SHA_STATE_WORDS];
    uint8_t block[SHA_BLOCK_BYTES];
    size_t position;
    memcpy(state, initial_state, sizeof state);
    memset(block, 0, sizeof block);
    memcpy(block, text.ptr, text.len);
    block[text.len] = 0x80u;
    put_length(block, (uint64_t)text.len * BITS_PER_BYTE);
    compress(state, block);
    for (position = 0; position < SHA_DIGEST_BYTES; position++) {
        out[position] = (uint8_t)(state[position / WORD_BYTES] >> (24u - BITS_PER_BYTE * (position % WORD_BYTES)));
    }
}

bool booktool_ref_of(core_str_t text, uint8_t ref[BANKBOOK_REF_BYTES]) {
    uint8_t full[SHA_DIGEST_BYTES];
    if (text.len == 0 || text.len > BANKBOOK_REF_TEXT_MAX) return false;
    if (bankbook_ref_from_text(text, ref)) return true;
    digest(text, full);
    memcpy(ref, full, BANKBOOK_REF_BYTES);
    return true;
}
