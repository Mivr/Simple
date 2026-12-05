#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "tools/bench/perf/perf.h"

enum { STATE_BYTES = 1037 };

static unsigned char state[STATE_BYTES];

static void fill(void) {
    for (size_t index = 0; index < sizeof state; index++) {
        state[index] = (unsigned char)(index * 31u + 3u);
    }
}

static void t_every_single_byte_change_changes_the_word_digest(ctest_t *test) {
    uint64_t original;
    uint32_t missed = 0;
    fill();
    original = perf_digest_words(state, sizeof state);
    for (size_t index = 0; index < sizeof state; index++) {
        for (uint32_t bit = 0; bit < 8u; bit++) {
            state[index] ^= (unsigned char)(1u << bit);
            missed += perf_digest_words(state, sizeof state) == original ? 1u : 0u;
            state[index] ^= (unsigned char)(1u << bit);
        }
    }
    CHECK_EQ_U64(test, missed, 0);
    CHECK_EQ_U64(test, perf_digest_words(state, sizeof state), original);
}

static void t_rounds_use_the_digest_asked_for(ctest_t *test) {
    fill();
    CHECK_EQ_U64(test, perf_digest_rounds(PERF_DIGEST_CRC, state, sizeof state, 1), rawfile_crc32c(state, sizeof state));
    CHECK_EQ_U64(test, perf_digest_rounds(PERF_DIGEST_WORDS, state, sizeof state, 1),
                 perf_digest_words(state, sizeof state));
    CHECK_EQ_U64(test, perf_digest_rounds(PERF_DIGEST_WORDS, state, sizeof state, 0), 0);
}

static void t_an_empty_state_has_the_start_value(ctest_t *test) {
    CHECK_EQ_U64(test, perf_digest_words(state, 0), 0xcbf29ce484222325u);
}

CTEST_SUITE("perf_digest",
            {"every_single_byte_change_changes_the_word_digest", t_every_single_byte_change_changes_the_word_digest},
            {"rounds_use_the_digest_asked_for", t_rounds_use_the_digest_asked_for},
            {"an_empty_state_has_the_start_value", t_an_empty_state_has_the_start_value})
