#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/src/cred_index.h"
#include "lib/fmt/cred/tests/credidx.h"

enum {
    VALUES = 32,
    FORM_BYTES = CRED_PATH_MAX + CRED_AUTHORIZATION_MAX + CRED_BODY_MAX,
    TEXT_BYTES = 1048576,
    BUILD_BOUND = 6000000,
    LOOKUP_BOUND = 18,
    ESCAPE_EVERY = 61
};

static const char g_alphabet[] = "GHIJKLMNOPQRSTUVWXYZghijklmnopqrstuvwxyz!#$%&()*+,-./:;<=>?@[]^_`{|}~";

static cred_index g_index;
static char g_values[VALUES][CRED_VALUE_MAX];
static char g_forms[FORM_BYTES];
static char g_text[TEXT_BYTES];

static double seconds_now(void) {
    struct timespec moment;
    if (timespec_get(&moment, TIME_UTC) != TIME_UTC) {
        return 0;
    }
    return (double)moment.tv_sec + (double)moment.tv_nsec / 1e9;
}

static void random_bytes(uint64_t *state, char *into, size_t length) {
    size_t letters = sizeof g_alphabet - 1;
    for (size_t index = 0; index < length; index++) {
        into[index] = g_alphabet[credidx_next(state) % letters];
    }
}

static uint64_t build_at_the_caps(double *spent) {
    uint64_t state = 0x538A;
    double start;
    uint64_t compared;
    memset(&g_index, 0, sizeof g_index);
    random_bytes(&state, &g_values[0][0], sizeof g_values);
    random_bytes(&state, g_forms, sizeof g_forms);
    start = seconds_now();
    for (size_t value = 0; value < VALUES; value++) {
        cred_index_add(&g_index, (core_str_t){g_values[value], CRED_VALUE_MAX});
    }
    cred_index_add(&g_index, (core_str_t){g_forms, CRED_PATH_MAX});
    cred_index_add(&g_index, (core_str_t){g_forms + CRED_PATH_MAX, CRED_AUTHORIZATION_MAX});
    cred_index_add(&g_index, (core_str_t){g_forms + CRED_PATH_MAX + CRED_AUTHORIZATION_MAX, CRED_BODY_MAX});
    compared = cred_index_order(&g_index);
    g_index.state = CRED_INDEX_SEALED;
    *spent = seconds_now() - start;
    return compared;
}

static void t_index_build_at_the_caps_stays_below_six_million_comparisons(ctest_t *test) {
    double spent = 0;
    uint64_t compared = build_at_the_caps(&spent);
    fprintf(stderr, "build: %u windows kept, %llu key comparisons, %.6f s\n", (unsigned)g_index.mixed,
            (unsigned long long)compared, spent);
    CHECK(test, compared < BUILD_BOUND);
    CHECK(test, g_index.mixed > VALUES * (CRED_VALUE_MAX - 7) && g_index.digits == 0);
    CHECK(test, !credidx_finds(&g_index, "no echo here"));
    CHECK(test, cred_index_finds(&g_index, (core_str_t){g_values[7] + 100, CRED_ECHO_MIN}));
    CHECK(test, cred_index_finds(&g_index, (core_str_t){g_forms + FORM_BYTES - CRED_ECHO_MIN, CRED_ECHO_MIN}));
}

static void t_index_build_of_a_full_index_stays_below_six_million_comparisons(ctest_t *test) {
    uint64_t state = 0x538B;
    uint64_t compared;
    memset(&g_index, 0, sizeof g_index);
    random_bytes(&state, g_text, CRED_INDEX_WINDOWS + 7);
    cred_index_add(&g_index, (core_str_t){g_text, CRED_INDEX_WINDOWS + 7});
    CHECK_EQ_U64(test, g_index.mixed, CRED_INDEX_WINDOWS);
    compared = cred_index_order(&g_index);
    fprintf(stderr, "full build: %llu key comparisons\n", (unsigned long long)compared);
    CHECK(test, compared < BUILD_BOUND);
}

static void escaped_text(uint64_t *state) {
    static const char *const escapes[] = {"\\n", "\\u00e9", "\\ud83d\\ude00", "\\\"", "\\/", "\\u0047"};
    random_bytes(state, g_text, TEXT_BYTES);
    for (size_t position = 0; position + 16 < TEXT_BYTES; position += ESCAPE_EVERY) {
        const char *escape = escapes[credidx_next(state) % 6];
        memcpy(g_text + position, escape, strlen(escape));
    }
}

static void t_index_search_costs_at_most_36_comparisons_per_stored_byte(ctest_t *test) {
    uint64_t state = 0x538C;
    double spent = 0;
    bool found = true;
    uint64_t compared;
    double start;
    (void)build_at_the_caps(&spent);
    escaped_text(&state);
    start = seconds_now();
    compared = cred_index_search(&g_index, (core_str_t){g_text, TEXT_BYTES}, &found);
    spent = seconds_now() - start;
    fprintf(stderr, "search with escapes: %llu key comparisons for %u bytes, %.6f s\n", (unsigned long long)compared,
            (unsigned)TEXT_BYTES, spent);
    CHECK(test, !found);
    CHECK(test, compared <= 2u * LOOKUP_BOUND * (uint64_t)TEXT_BYTES);
    CHECK(test, compared > (uint64_t)LOOKUP_BOUND * TEXT_BYTES);
}

static void t_index_search_without_a_backslash_reads_one_stream(ctest_t *test) {
    uint64_t state = 0x538D;
    double spent = 0;
    bool found = true;
    uint64_t compared;
    double start;
    (void)build_at_the_caps(&spent);
    random_bytes(&state, g_text, TEXT_BYTES);
    start = seconds_now();
    compared = cred_index_search(&g_index, (core_str_t){g_text, TEXT_BYTES}, &found);
    spent = seconds_now() - start;
    fprintf(stderr, "search without escapes: %llu key comparisons for %u bytes, %.6f s\n", (unsigned long long)compared,
            (unsigned)TEXT_BYTES, spent);
    CHECK(test, !found);
    CHECK(test, compared <= (uint64_t)LOOKUP_BOUND * TEXT_BYTES);
    CHECK(test, compared > (uint64_t)(LOOKUP_BOUND - 2) * (TEXT_BYTES - 7));
    start = seconds_now();
    cred_index_wipe(&g_index);
    fprintf(stderr, "wipe: %.6f s\n", seconds_now() - start);
    CHECK(test, credidx_all_zero(&g_index, sizeof g_index));
}

CTEST_SUITE("cred_index_cost",
            {"index_build_at_the_caps_stays_below_six_million_comparisons",
             t_index_build_at_the_caps_stays_below_six_million_comparisons},
            {"index_build_of_a_full_index_stays_below_six_million_comparisons",
             t_index_build_of_a_full_index_stays_below_six_million_comparisons},
            {"index_search_costs_at_most_36_comparisons_per_stored_byte",
             t_index_search_costs_at_most_36_comparisons_per_stored_byte},
            {"index_search_without_a_backslash_reads_one_stream", t_index_search_without_a_backslash_reads_one_stream})
