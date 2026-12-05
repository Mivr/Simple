#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/icash_request.h"

static bool local_text_is(int64_t utc, const char *expected) {
    char out[ICASH_REQUEST_LOCAL_TEXT_BYTES + 1];
    size_t written;
    memset(out, 0, sizeof out);
    written = icash_request_local_text(utc, out);
    return written == ICASH_REQUEST_LOCAL_TEXT_BYTES && strcmp(out, expected) == 0;
}

static void t_local_text_writes_wall_time_in_winter_and_summer(ctest_t *test) {
    CHECK(test, local_text_is(1764964800, "2025-12-05 22:00:00"));
    CHECK(test, local_text_is(1751400000, "2025-07-01 23:00:00"));
    CHECK(test, local_text_is(1764360000, "2025-11-28 22:00:00"));
    CHECK(test, local_text_is(1743296399, "2025-03-30 02:59:59"));
    CHECK(test, local_text_is(1743296400, "2025-03-30 04:00:00"));
    CHECK(test, local_text_is(1, "1970-01-01 02:00:01"));
}

static void t_local_text_refuses_no_room_and_a_time_outside_the_calendar(ctest_t *test) {
    char out[ICASH_REQUEST_LOCAL_TEXT_BYTES];
    CHECK_EQ_U64(test, icash_request_local_text(1764964800, NULL), 0);
    CHECK_EQ_U64(test, icash_request_local_text(0, out), 0);
    CHECK_EQ_U64(test, icash_request_local_text(-60, out), 0);
    CHECK_EQ_U64(test, icash_request_local_text(INT64_MIN, out), 0);
    CHECK_EQ_U64(test, icash_request_local_text(ICASH_REQUEST_UTC_MAX, out), 0);
    CHECK_EQ_U64(test, icash_request_local_text(INT64_MAX, out), 0);
    CHECK_EQ_U64(test, icash_request_local_text(1764964800, out), ICASH_REQUEST_LOCAL_TEXT_BYTES);
}

CTEST_SUITE("icash_request_text",
            {"local_text_writes_wall_time_in_winter_and_summer", t_local_text_writes_wall_time_in_winter_and_summer},
            {"local_text_refuses_no_room_and_a_time_outside_the_calendar",
             t_local_text_refuses_no_room_and_a_time_outside_the_calendar})
