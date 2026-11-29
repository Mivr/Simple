#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/caltool/caltool.h"

void ctfx_reset(void);
void ctfx_set_brand(uint8_t brand, const char *name, const char *url_base);
cal_event_core_t ctfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
void ctfx_put(const cal_event_core_t *c, const char *name, size_t name_len, const char *slug);
void ctfx_add(unsigned n, int64_t start, int64_t end, uint8_t brand, const char *name, const char *slug);
void ctfx_set_now(int64_t now_utc);
bool ctfx_call(const char *args_json, size_t text_cap, bool *is_error);
bool ctfx_call_ctx(void *ctx, bool *is_error);
const char *ctfx_text(void);
const json_value_t *ctfx_result(void);
const json_value_t *ctfx_member(const json_value_t *obj, const char *key);
bool ctfx_member_is(const json_value_t *obj, const char *key, const char *expected);
bool ctfx_member_is_bytes(const json_value_t *obj, const char *key, const char *expected, size_t n);
int64_t ctfx_member_int(const json_value_t *obj, const char *key);
bool ctfx_member_bool(const json_value_t *obj, const char *key);
const cal_slice_t *ctfx_slice(void);

static const json_value_t *first_event(void) {
    return json_at(ctfx_member(ctfx_result(), "events"), 0);
}

static void expect_times(ctest_t *t, int64_t start, int64_t end, const char *iso_start, const char *iso_end) {
    bool is_error = true;
    const json_value_t *e;
    ctfx_reset();
    ctfx_set_brand(1, "Invented Brand", "");
    ctfx_add(1, start, end, 1, "Time check", "");
    CHECK(t, ctfx_call(NULL, 4096, &is_error));
    CHECK(t, !is_error);
    e = first_event();
    CHECK(t, ctfx_member_is(e, "start_utc", iso_start));
    CHECK(t, ctfx_member_is(e, "end_utc", iso_end));
}

static void expect_now(ctest_t *t, int64_t now, const char *iso) {
    bool is_error = true;
    ctfx_reset();
    ctfx_set_now(now);
    CHECK(t, ctfx_call(NULL, 4096, &is_error));
    CHECK(t, ctfx_member_is(ctfx_result(), "now_utc", iso));
}

static void t_unix_epoch(ctest_t *t) {
    expect_times(t, 0, 0, "1970-01-01T00:00:00Z", "1970-01-01T00:00:00Z");
}

static void t_leap_day_of_a_century_year(ctest_t *t) {
    expect_times(t, 951782400, 951782400, "2000-02-29T00:00:00Z", "2000-02-29T00:00:00Z");
}

static void t_last_second_of_a_leap_day_and_the_next_second(ctest_t *t) {
    expect_times(t, 1709251199, 1709251200, "2024-02-29T23:59:59Z", "2024-03-01T00:00:00Z");
}

static void t_last_second_of_a_year(ctest_t *t) {
    expect_times(t, 1767225599, 1767225600, "2025-12-31T23:59:59Z", "2026-01-01T00:00:00Z");
}

static void t_century_year_that_is_not_a_leap_year(ctest_t *t) {
    expect_times(t, 4102444800, 4107542400, "2100-01-01T00:00:00Z", "2100-03-01T00:00:00Z");
}

static void t_far_future_last_second_of_year_9999(ctest_t *t) {
    expect_times(t, 253402300799, 253402300799, "9999-12-31T23:59:59Z", "9999-12-31T23:59:59Z");
}

static void t_example_from_the_contract(ctest_t *t) {
    expect_times(t, 1796500800, 1796504400, "2026-12-05T20:00:00Z", "2026-12-05T21:00:00Z");
}

static void t_now_utc_uses_the_same_conversion(ctest_t *t) {
    expect_now(t, 0, "1970-01-01T00:00:00Z");
    expect_now(t, 1709251199, "2024-02-29T23:59:59Z");
    expect_now(t, 253402300799, "9999-12-31T23:59:59Z");
}

static void t_times_before_1970_show_as_1970(ctest_t *t) {
    expect_now(t, -1, "1970-01-01T00:00:00Z");
}

static void t_times_after_year_9999_show_as_the_last_second(ctest_t *t) {
    expect_now(t, 253402300800, "9999-12-31T23:59:59Z");
}

CTEST_SUITE("caltool_time", { "unix_epoch", t_unix_epoch },
            { "leap_day_of_a_century_year", t_leap_day_of_a_century_year },
            { "last_second_of_a_leap_day_and_the_next_second", t_last_second_of_a_leap_day_and_the_next_second },
            { "last_second_of_a_year", t_last_second_of_a_year },
            { "century_year_that_is_not_a_leap_year", t_century_year_that_is_not_a_leap_year },
            { "far_future_last_second_of_year_9999", t_far_future_last_second_of_year_9999 },
            { "example_from_the_contract", t_example_from_the_contract },
            { "now_utc_uses_the_same_conversion", t_now_utc_uses_the_same_conversion },
            { "times_before_1970_show_as_1970", t_times_before_1970_show_as_1970 },
            { "times_after_year_9999_show_as_the_last_second", t_times_after_year_9999_show_as_the_last_second })
