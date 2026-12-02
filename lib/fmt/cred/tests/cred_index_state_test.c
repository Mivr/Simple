#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credidx.h"

enum { FILL_ROOM = CRED_INDEX_WINDOWS + 128, DIGIT_RUN = 40 };

static cred_index g_index;
static char g_fill[FILL_ROOM];

static core_str_t repeated(char symbol, size_t length) {
    memset(g_fill, symbol, length);
    return (core_str_t){g_fill, length};
}

static void open_index(void) {
    memset(&g_index, 0, sizeof g_index);
}

static void t_index_fails_closed(ctest_t *test) {
    const char *text = "nothing secret here at all";
    open_index();
    cred_index_add(&g_index, credidx_view("FakeTok3n-not-real"));
    CHECK(test, credidx_finds(&g_index, text));
    CHECK(test, credidx_finds(&g_index, ""));
    cred_index_seal(&g_index);
    CHECK(test, !credidx_finds(&g_index, text));
    cred_index_add(&g_index, credidx_view("another-fake-value"));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    CHECK(test, credidx_finds(&g_index, text));
    cred_index_seal(&g_index);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    CHECK(test, credidx_finds(&g_index, text));
}

static void t_index_fails_closed_on_null_views(ctest_t *test) {
    const char *text = "nothing secret here at all";
    open_index();
    cred_index_add(&g_index, (core_str_t){NULL, 3});
    cred_index_seal(&g_index);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    CHECK(test, credidx_finds(&g_index, text));
    CHECK(test, cred_index_finds(NULL, credidx_view(text)));
    open_index();
    cred_index_seal(&g_index);
    CHECK(test, cred_index_finds(&g_index, (core_str_t){NULL, 1}));
    CHECK(test, !cred_index_finds(&g_index, (core_str_t){NULL, 0}));
    CHECK(test, !credidx_finds(&g_index, text));
}

static void t_index_add_after_the_seal_fails_even_when_empty(ctest_t *test) {
    open_index();
    cred_index_seal(&g_index);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_SEALED);
    cred_index_add(&g_index, credidx_view(""));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    CHECK(test, credidx_finds(&g_index, "x"));
    cred_index_add(NULL, credidx_view("FakeTok3n-not-real"));
    cred_index_seal(NULL);
    cred_index_wipe(NULL);
    CHECK(test, cred_index_finds(NULL, credidx_view("")));
}

static void t_index_holds_its_capacity_and_fails_one_past(ctest_t *test) {
    open_index();
    cred_index_add(&g_index, repeated('x', CRED_INDEX_WINDOWS + 7));
    CHECK_EQ_U64(test, g_index.mixed, CRED_INDEX_WINDOWS);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_OPEN);
    cred_index_seal(&g_index);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_SEALED);
    CHECK_EQ_U64(test, g_index.mixed, 1);
    CHECK(test, credidx_finds(&g_index, "<xxxxxxxx>"));
    CHECK(test, !credidx_finds(&g_index, "<xxxxxxx>"));
    open_index();
    cred_index_add(&g_index, repeated('x', CRED_INDEX_WINDOWS + 8));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    CHECK_EQ_U64(test, g_index.mixed, CRED_INDEX_WINDOWS);
    cred_index_seal(&g_index);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    CHECK(test, credidx_finds(&g_index, "nothing secret here at all"));
    CHECK(test, credidx_finds(&g_index, ""));
}

static void t_index_counts_both_regions_against_one_capacity(ctest_t *test) {
    open_index();
    cred_index_add(&g_index, repeated('7', DIGIT_RUN));
    CHECK_EQ_U64(test, g_index.digits, DIGIT_RUN - 11);
    cred_index_add(&g_index, repeated('x', CRED_INDEX_WINDOWS - (DIGIT_RUN - 11) + 7));
    CHECK_EQ_U64(test, (uint64_t)g_index.mixed + g_index.digits, CRED_INDEX_WINDOWS);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_OPEN);
    cred_index_add(&g_index, credidx_view("yyyyyyy"));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_OPEN);
    cred_index_add(&g_index, credidx_view("12345678901"));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_OPEN);
    cred_index_add(&g_index, credidx_view("123456789012"));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    CHECK(test, credidx_finds(&g_index, "no digits"));
    open_index();
    cred_index_add(&g_index, repeated('x', CRED_INDEX_WINDOWS - 1 + 7));
    cred_index_add(&g_index, credidx_view("abcdef0123"));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_OPEN);
    cred_index_seal(&g_index);
    CHECK(test, credidx_finds(&g_index, "ABCDEF0123"));
    CHECK(test, !credidx_finds(&g_index, "ABCDEF012"));
}

static void t_index_with_a_corrupt_count_fails_closed(ctest_t *test) {
    open_index();
    g_index.mixed = CRED_INDEX_WINDOWS;
    g_index.digits = 1;
    cred_index_seal(&g_index);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    open_index();
    g_index.state = CRED_INDEX_SEALED;
    g_index.digits = CRED_INDEX_WINDOWS + 1;
    CHECK(test, credidx_finds(&g_index, "anything"));
    g_index.state = CRED_INDEX_SEALED + 7;
    g_index.digits = 0;
    CHECK(test, credidx_finds(&g_index, "anything"));
    open_index();
    g_index.mixed = UINT32_MAX;
    cred_index_add(&g_index, credidx_view("FakeTok3n-not-real"));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
}

static void t_index_wipe_leaves_zero(ctest_t *test) {
    static const char *const values[] = {"FakeTok3n-not-real-0000", "0123456789abcdef", "314159265358979323846"};
    core_str_t piece = credidx_view("keTok3n-");
    credidx_build(&g_index, values, 3);
    CHECK(test, g_index.mixed > 0 && g_index.digits > 0);
    CHECK(test, credidx_holds(&g_index, sizeof g_index, piece));
    CHECK(test, credidx_finds(&g_index, "FakeTok3n"));
    cred_index_wipe(&g_index);
    CHECK(test, credidx_all_zero(&g_index, sizeof g_index));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_OPEN);
    cred_index_add(&g_index, credidx_view("FakeTok3n-not-real"));
    cred_index_add(&g_index, repeated('x', CRED_INDEX_WINDOWS + 100));
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_FAILED);
    cred_index_wipe(&g_index);
    CHECK(test, credidx_all_zero(&g_index, sizeof g_index));
    cred_index_seal(&g_index);
    CHECK(test, !credidx_finds(&g_index, "FakeTok3n-not-real"));
}

static void t_index_seal_drops_repeats_and_leaves_the_rest_zero(ctest_t *test) {
    static const char *const values[] = {"FakeTok3n-not-real", "FakeTok3n-not-real", "777777777777777", "777777777777"};
    credidx_build(&g_index, values, 4);
    CHECK_EQ_U64(test, g_index.mixed, 11);
    CHECK_EQ_U64(test, g_index.digits, 1);
    CHECK(test, credidx_all_zero(g_index.windows + g_index.mixed,
                                 (CRED_INDEX_WINDOWS - g_index.mixed - g_index.digits) * sizeof g_index.windows[0]));
    for (uint32_t index = 1; index < g_index.mixed; index++) {
        CHECK(test, g_index.windows[index - 1] < g_index.windows[index]);
    }
    CHECK(test, credidx_finds(&g_index, "777777777777"));
    cred_index_seal(&g_index);
    CHECK_EQ_U64(test, g_index.state, CRED_INDEX_SEALED);
    CHECK_EQ_U64(test, g_index.mixed, 11);
}

CTEST_SUITE("cred_index_state", {"index_fails_closed", t_index_fails_closed},
            {"index_fails_closed_on_null_views", t_index_fails_closed_on_null_views},
            {"index_add_after_the_seal_fails_even_when_empty", t_index_add_after_the_seal_fails_even_when_empty},
            {"index_holds_its_capacity_and_fails_one_past", t_index_holds_its_capacity_and_fails_one_past},
            {"index_counts_both_regions_against_one_capacity", t_index_counts_both_regions_against_one_capacity},
            {"index_with_a_corrupt_count_fails_closed", t_index_with_a_corrupt_count_fails_closed},
            {"index_wipe_leaves_zero", t_index_wipe_leaves_zero},
            {"index_seal_drops_repeats_and_leaves_the_rest_zero", t_index_seal_drops_repeats_and_leaves_the_rest_zero})
