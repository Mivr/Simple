#include "ctest/ctest.h"
#include "tools/parity/keys/clock.h"
#include "tools/parity/keys/tests/keyfx.h"

enum { SKEW_S = 60 };

static keyfx_row_t g_rows[KEYFX_ROWS_MAX];

static int64_t clock_bound(const char *name) {
    core_str_t text = keyfx_setting(keyfx_file(parity_clock, parity_clock_len), name);
    int64_t value = 0;
    for (size_t index = 0; index < text.len; index++) {
        value = value * 10 + (text.ptr[index] - '0');
    }
    return value;
}

static bool window_is(const keyfx_row_t *row, const char *window) {
    return core_str_eq(row->window, core_str_from_cstr(window));
}

static bool covers(const keyfx_row_t *row, int64_t first_utc, int64_t last_utc) {
    int64_t exp_utc = 0;
    int64_t nbf_utc = 0;
    return keyfx_claim_number(row, "exp", &exp_utc) && keyfx_claim_number(row, "nbf", &nbf_utc) &&
           nbf_utc - SKEW_S <= first_utc && exp_utc + SKEW_S > last_utc;
}

static bool before(const keyfx_row_t *row, int64_t first_utc) {
    int64_t exp_utc = 0;
    return keyfx_claim_number(row, "exp", &exp_utc) && exp_utc + SKEW_S <= first_utc;
}

static bool after(const keyfx_row_t *row, int64_t last_utc) {
    int64_t nbf_utc = 0;
    return keyfx_claim_number(row, "nbf", &nbf_utc) && nbf_utc - SKEW_S > last_utc;
}

static bool holds(const keyfx_row_t *row, int64_t first_utc, int64_t last_utc) {
    if (window_is(row, "covers")) {
        return covers(row, first_utc, last_utc);
    }
    if (window_is(row, "past")) {
        return before(row, first_utc);
    }
    return window_is(row, "future") && after(row, last_utc);
}

static void t_the_validity_covers_the_case_clock(ctest_t *test) {
    int64_t first_utc = clock_bound("from");
    int64_t last_utc = clock_bound("to");
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    CHECK(test, first_utc > 0 && last_utc > first_utc);
    for (size_t index = 0; index < count; index++) {
        CHECK(test, holds(&g_rows[index], first_utc, last_utc));
    }
}

static void t_the_case_clock_is_a_wide_whole_interval(ctest_t *test) {
    CHECK(test, clock_bound("from") <= 1700000000);
    CHECK(test, clock_bound("to") >= 1900000000);
}

CTEST_SUITE("keys_clock", {"the_validity_covers_the_case_clock", t_the_validity_covers_the_case_clock},
            {"the_case_clock_is_a_wide_whole_interval", t_the_case_clock_is_a_wide_whole_interval})
