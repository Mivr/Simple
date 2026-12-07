#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/evstep/tests/flip.h"

enum { LONGEST = 200, SHIFTS = 8, WORD = 8, SPANS = 7 };

typedef struct owned_case {
    uint16_t state;
    uint32_t offset;
    uint32_t bytes;
} owned_case;

static _Alignas(8) unsigned char room[LONGEST + SHIFTS + WORD];

static const uint64_t first_words[] = {0, 1, 7, 1000, (uint64_t)1 << 40, UINT64_MAX - 3u};

static const owned_case spans[SPANS] = {{FLIP_NEAR_STATE, FLIP_OWNED_AT, FLIP_OWNED_BYTES},
                                        {FLIP_LATE_STATE, 0, FLIP_KEEP_BYTES},
                                        {FLIP_LATE_STATE, 5, 8},
                                        {FLIP_FAR_STATE, FLIP_FAR_BYTES - 1u, 1},
                                        {FLIP_FAR_STATE, 6, 100},
                                        {FLIP_NEAR_STATE, 16, 0},
                                        {FLIP_NEAR_STATE, 0, 1}};

static uint64_t reference_mix(uint64_t value) {
    uint64_t mixed = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebu;
    return mixed ^ (mixed >> 31);
}

static uint64_t reference_sum(const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    uint64_t sum = 0;
    for (uint32_t index = 0; index < count; index += WORD) {
        uint64_t word = 0;
        uint64_t key = (first_word + index / WORD + 1u) * 0x9e3779b97f4a7c15u;
        memcpy(&word, bytes + index, count - index < WORD ? count - index : WORD);
        sum += reference_mix(word + key);
    }
    return sum;
}

static uint64_t reference_digest(const unsigned char *bytes, uint32_t count) {
    return reference_mix(reference_sum(bytes, count, 0) + reference_mix(count + 0xd6e8feb86659fd93u));
}

static uint32_t missed_at(uint32_t shift, uint32_t count) {
    uint32_t missed = 0;
    for (uint32_t first = 0; first < sizeof first_words / sizeof first_words[0]; first++) {
        uint64_t expected = reference_sum(room + shift, count, first_words[first]);
        if (evstep_word_sum(room + shift, count, first_words[first]) != expected) missed++;
    }
    if (evstep_word_digest(room + shift, count) != reference_digest(room + shift, count)) missed++;
    return missed;
}

static void t_the_word_sum_is_the_sum_of_its_terms(ctest_t *test) {
    uint32_t missed = 0;
    for (uint32_t index = 0; index < sizeof room; index++) room[index] = (unsigned char)(index * 151u + 17u);
    for (uint32_t shift = 0; shift < SHIFTS; shift++) {
        for (uint32_t count = 0; count <= LONGEST; count++) missed += missed_at(shift, count);
    }
    CHECK_EQ_U64(test, missed, 0);
}

static uint64_t reference_states(void) {
    uint64_t sum = 0;
    uint64_t words = 0;
    uint64_t bytes = 0;
    for (uint32_t state = 0; state < FLIP_STATES; state++) {
        sum += reference_sum(flip_states[state].bytes, flip_states[state].count, words);
        words += (flip_states[state].count + WORD - 1u) / WORD;
        bytes += flip_states[state].count;
    }
    return reference_mix(sum + reference_mix(bytes + 0xd6e8feb86659fd93u));
}

static void t_the_states_digest_is_one_sum_over_every_state(ctest_t *test) {
    lab_kit *kit = flip_open();
    CHECK_EQ_U64(test, evstep_states_digest(&kit->plan, NULL, 0), reference_states());
    flip_states[FLIP_FAR_STATE].bytes[FLIP_FAR_BYTES - 1u] ^= 0x80u;
    CHECK_EQ_U64(test, evstep_states_digest(&kit->plan, NULL, 0), reference_states());
}

static uint64_t kept_term(const flip_state *state, const owned_case *span, uint32_t index, uint64_t position) {
    unsigned char image[WORD] = {0};
    uint32_t start = index * WORD;
    uint32_t count = state->count - start < WORD ? state->count - start : WORD;
    uint32_t last = state->count - span->offset < span->bytes ? state->count : span->offset + span->bytes;
    uint32_t owned = 0;
    uint64_t word;
    memcpy(image, state->bytes + start, count);
    for (uint32_t byte = 0; byte < count; byte++) {
        if (start + byte < span->offset || start + byte >= last) continue;
        image[byte] = 0;
        owned++;
    }
    if (owned == count) return 0;
    memcpy(&word, image, sizeof word);
    return reference_mix(word + (position + 1u) * 0x9e3779b97f4a7c15u);
}

static uint64_t reference_without(const owned_case *span) {
    uint64_t sum = 0;
    uint64_t words = 0;
    uint64_t bytes = 0;
    for (uint32_t index = 0; index < FLIP_STATES; index++) {
        const flip_state *state = &flip_states[index];
        uint32_t count = (state->count + WORD - 1u) / WORD;
        for (uint32_t word = 0; word < count; word++) {
            if (index == span->state) sum += kept_term(state, span, word, words + word);
            else sum += reference_sum(state->bytes + word * WORD, state->count - word * WORD < WORD ? state->count - word * WORD : WORD, words + word);
        }
        words += count;
        bytes += state->count;
    }
    return reference_mix(sum + reference_mix(bytes + 0xd6e8feb86659fd93u));
}

static void t_a_digest_without_owned_bytes_leaves_out_exactly_them(ctest_t *test) {
    lab_kit *kit = flip_open();
    for (uint32_t index = 0; index < SPANS; index++) {
        const owned_case *span = &spans[index];
        uint64_t without = evstep_states_digest(&kit->plan, flip_states[span->state].bytes + span->offset, span->bytes);
        CHECK_EQ_U64(test, without, reference_without(span));
    }
}

static evstep_tally tally_of(const lab_kit *kit, const owned_case *span, bool whole) {
    evstep_tally tally = {.owned = flip_states[span->state].bytes + span->offset, .owned_bytes = span->bytes,
                          .whole = whole, .kept = 0, .owned_terms = 0, .words = 0, .bytes = 0};
    evstep_states_tally(&kit->plan, &tally);
    return tally;
}

static void t_the_owned_terms_read_alone_equal_those_of_a_whole_pass(ctest_t *test) {
    lab_kit *kit = flip_open();
    evstep_tally full = {.owned = NULL, .owned_bytes = 0, .whole = true, .kept = 0, .owned_terms = 0, .words = 0,
                         .bytes = 0};
    evstep_states_tally(&kit->plan, &full);
    CHECK_EQ_U64(test, full.owned_terms, 0);
    for (uint32_t index = 0; index < SPANS; index++) {
        evstep_tally whole = tally_of(kit, &spans[index], true);
        evstep_tally alone = tally_of(kit, &spans[index], false);
        CHECK_EQ_U64(test, alone.owned_terms, whole.owned_terms);
        CHECK_EQ_U64(test, whole.kept + whole.owned_terms, full.kept);
        CHECK_EQ_U64(test, alone.words, full.words);
        CHECK_EQ_U64(test, alone.bytes, full.bytes);
    }
}

CTEST_SUITE("evstep_sum", {"the_word_sum_is_the_sum_of_its_terms", t_the_word_sum_is_the_sum_of_its_terms},
            {"the_states_digest_is_one_sum_over_every_state", t_the_states_digest_is_one_sum_over_every_state},
            {"a_digest_without_owned_bytes_leaves_out_exactly_them",
             t_a_digest_without_owned_bytes_leaves_out_exactly_them},
            {"the_owned_terms_read_alone_equal_those_of_a_whole_pass",
             t_the_owned_terms_read_alone_equal_those_of_a_whole_pass})
