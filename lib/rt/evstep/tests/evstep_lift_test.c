#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/src/evstep_internal.h"

enum { PAGES = 3, LONGEST = PAGES * EVSTEP_ZERO_PAGE + 3 * EVSTEP_ZERO_BLOCK + 7, SHIFTS = 8, PATTERNS = 6 };

static _Alignas(8) unsigned char room[LONGEST + SHIFTS];
static _Alignas(8) unsigned char zeros[LONGEST + SHIFTS];

static const uint64_t first_words[] = {0, 1, 511, (uint64_t)1 << 40, UINT64_MAX - 700u};

static const uint32_t lengths[] = {0, 1, 7, 8, 9, EVSTEP_ZERO_BLOCK - 1, EVSTEP_ZERO_BLOCK, EVSTEP_ZERO_BLOCK + 1,
                                   EVSTEP_ZERO_PAGE - 1, EVSTEP_ZERO_PAGE, EVSTEP_ZERO_PAGE + 1, LONGEST - 1, LONGEST};

static bool marked(uint32_t pattern, uint32_t index) {
    if (pattern == 1) return true;
    if (pattern == 2) return index % EVSTEP_ZERO_PAGE < 40u;
    if (pattern == 3) return index % 1009u == 0;
    if (pattern == 4) return index % EVSTEP_ZERO_BLOCK == 0 || index % EVSTEP_ZERO_PAGE == EVSTEP_ZERO_PAGE - 1u;
    return pattern == 5 && index + 1u >= sizeof room - SHIFTS;
}

static void fill_pattern(uint32_t pattern) {
    for (uint32_t index = 0; index < sizeof room; index++) {
        room[index] = marked(pattern, index) ? (unsigned char)(index * 151u + 59u) : 0;
    }
}

static uint32_t missed_lengths(uint32_t shift) {
    uint32_t missed = 0;
    for (uint32_t length = 0; length < sizeof lengths / sizeof lengths[0]; length++) {
        for (uint32_t first = 0; first < sizeof first_words / sizeof first_words[0]; first++) {
            uint32_t count = lengths[length];
            uint64_t old_sum = evstep_word_sum(room + shift, count, first_words[first]);
            uint64_t zero_sum = evstep_word_sum(zeros, count, first_words[first]);
            if (evstep_lifted_sum(room + shift, count, first_words[first]) != old_sum - zero_sum) missed++;
        }
    }
    return missed;
}

static void t_a_lifted_sum_is_the_word_sum_less_that_of_zeros(ctest_t *test) {
    uint32_t missed = 0;
    for (uint32_t pattern = 0; pattern < PATTERNS; pattern++) {
        fill_pattern(pattern);
        for (uint32_t shift = 0; shift < SHIFTS; shift++) missed += missed_lengths(shift);
    }
    CHECK_EQ_U64(test, missed, 0);
}

static uint32_t moved_sums(void) {
    uint32_t moved = 0;
    for (uint32_t length = 0; length < sizeof lengths / sizeof lengths[0]; length++) {
        uint32_t count = lengths[length];
        unsigned char *alone = malloc(count > 0 ? count : 1u);
        if (alone == NULL) return UINT32_MAX;
        memcpy(alone, room, count);
        if (evstep_lifted_sum(alone, count, 3) != evstep_lifted_sum(room, count, 3)) moved++;
        free(alone);
    }
    return moved;
}

static void t_a_lifted_sum_reads_no_byte_past_its_count(ctest_t *test) {
    for (uint32_t pattern = 0; pattern < PATTERNS; pattern++) {
        fill_pattern(pattern);
        CHECK_EQ_U64(test, moved_sums(), 0);
    }
}

static void t_a_lifted_term_is_the_word_term_less_that_of_zero(ctest_t *test) {
    uint64_t words[] = {0, 1, 0x80, UINT64_MAX, 0x0123456789abcdefu};
    for (uint32_t word = 0; word < sizeof words / sizeof words[0]; word++) {
        for (uint32_t first = 0; first < sizeof first_words / sizeof first_words[0]; first++) {
            uint64_t position = first_words[first];
            uint64_t expected = evstep_word_term(words[word], position) - evstep_word_term(0, position);
            CHECK_EQ_U64(test, evstep_lifted_term(words[word], position), expected);
        }
    }
    CHECK_EQ_U64(test, evstep_lifted_term(0, 77), 0);
}

static evstep_tally tally_of(const unsigned char *state, uint32_t owned_at, uint32_t owned_bytes, bool lifted) {
    evstep_tally tally = {.owned = state + owned_at, .owned_bytes = owned_bytes, .whole = true, .kept = 0,
                          .owned_terms = 0, .words = 3, .bytes = 0, .lifted = lifted};
    evstep_state_tally(&tally, state, LONGEST);
    return tally;
}

static void t_a_lifted_tally_differs_from_the_old_by_the_tally_of_zeros(ctest_t *test) {
    const uint32_t spans[][2] = {{0, 1}, {5, 13}, {EVSTEP_ZERO_PAGE - 3u, 11}, {LONGEST - 2u, 9}, {64, 0}};
    fill_pattern(2);
    for (uint32_t index = 0; index < sizeof spans / sizeof spans[0]; index++) {
        evstep_tally old_tally = tally_of(room, spans[index][0], spans[index][1], false);
        evstep_tally zero_tally = tally_of(zeros, spans[index][0], spans[index][1], false);
        evstep_tally lifted = tally_of(room, spans[index][0], spans[index][1], true);
        CHECK_EQ_U64(test, lifted.kept, old_tally.kept - zero_tally.kept);
        CHECK_EQ_U64(test, lifted.owned_terms, old_tally.owned_terms - zero_tally.owned_terms);
        CHECK_EQ_U64(test, lifted.words, old_tally.words);
        CHECK_EQ_U64(test, lifted.bytes, old_tally.bytes);
    }
}

static void t_zero_is_found_only_where_every_byte_is_zero(ctest_t *test) {
    memset(room, 0, sizeof room);
    CHECK(test, evstep_zero(room, sizeof room));
    CHECK(test, evstep_zero(room, 0));
    for (uint32_t index = 0; index < sizeof room; index += 13u) {
        room[index] = 1;
        CHECK(test, !evstep_zero(room, sizeof room));
        CHECK(test, evstep_zero(room, index));
        CHECK(test, evstep_zero(room + index + 1u, sizeof room - index - 1u));
        room[index] = 0;
    }
}

CTEST_SUITE("evstep_lift",
            {"a_lifted_sum_is_the_word_sum_less_that_of_zeros", t_a_lifted_sum_is_the_word_sum_less_that_of_zeros},
            {"a_lifted_sum_reads_no_byte_past_its_count", t_a_lifted_sum_reads_no_byte_past_its_count},
            {"a_lifted_term_is_the_word_term_less_that_of_zero", t_a_lifted_term_is_the_word_term_less_that_of_zero},
            {"a_lifted_tally_differs_from_the_old_by_the_tally_of_zeros",
             t_a_lifted_tally_differs_from_the_old_by_the_tally_of_zeros},
            {"zero_is_found_only_where_every_byte_is_zero", t_zero_is_found_only_where_every_byte_is_zero})
