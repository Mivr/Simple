#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static const uint64_t position_spacing = 0x9e3779b97f4a7c15u;
static const uint64_t length_salt = 0xd6e8feb86659fd93u;
static const uint64_t scramble_first = 0xbf58476d1ce4e5b9u;
static const uint64_t scramble_second = 0x94d049bb133111ebu;

static uint64_t scramble(uint64_t value) {
    value ^= value >> 30;
    value *= scramble_first;
    value ^= value >> 27;
    value *= scramble_second;
    return value ^ (value >> 31);
}

static uint64_t tail_word(const unsigned char *bytes, uint32_t count) {
    uint64_t word = 0;
    memcpy(&word, bytes, count);
    return word;
}

uint64_t evstep_word_term(uint64_t word, uint64_t position) {
    return scramble(word + (position + 1u) * position_spacing);
}

uint64_t evstep_word_sum(const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    uint64_t sum = 0;
    uint64_t position_key = (first_word + 1u) * position_spacing;
    uint32_t index = 0;
    for (; count - index >= sizeof(uint64_t); index += sizeof(uint64_t)) {
        uint64_t word;
        memcpy(&word, bytes + index, sizeof word);
        sum += scramble(word + position_key);
        position_key += position_spacing;
    }
    if (index < count) sum += scramble(tail_word(bytes + index, count - index) + position_key);
    return sum;
}

uint64_t evstep_word_close(uint64_t sum, uint64_t count) {
    return scramble(sum + scramble(count + length_salt));
}

uint64_t evstep_word_digest(const unsigned char *bytes, uint32_t count) {
    return evstep_word_close(evstep_word_sum(bytes, count, 0), count);
}

uint64_t evstep_word_chain(uint64_t digest, uint64_t value) {
    return scramble(scramble(digest) + value);
}
