#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_request/viva_request.h"

enum { WINTER_FROM = 1795860000, SUMMER_FROM = 1783846800, WINTER_NOW = 1796032800 };

static bool local_is(int64_t utc, const char *expected) {
    char out[VIVA_REQUEST_LOCAL_TEXT_BYTES + 1];
    memset(out, 0, sizeof out);
    return viva_request_local_text(utc, out) == VIVA_REQUEST_LOCAL_TEXT_BYTES && strcmp(out, expected) == 0;
}

static bool offset_is(int64_t utc, const char *expected) {
    char out[VIVA_REQUEST_OFFSET_TEXT_BYTES + 1];
    memset(out, 0, sizeof out);
    return viva_request_offset_text(utc, out) == VIVA_REQUEST_OFFSET_TEXT_BYTES && strcmp(out, expected) == 0;
}

static void t_local_text_follows_sofia_time_in_winter_and_summer(ctest_t *test) {
    CHECK(test, local_is(WINTER_FROM, "2026-11-28T12:00:00"));
    CHECK(test, local_is(SUMMER_FROM, "2026-07-12T12:00:00"));
    CHECK(test, local_is(1774745999, "2026-03-29T02:59:59"));
    CHECK(test, local_is(1774746000, "2026-03-29T04:00:00"));
    CHECK(test, local_is(1, "1970-01-01T02:00:01"));
    CHECK(test, local_is(VIVA_REQUEST_UTC_MAX - 1, "2199-12-31T01:59:59"));
}

static void t_offset_text_carries_the_offset_of_that_moment(ctest_t *test) {
    CHECK(test, offset_is(WINTER_FROM, "2026-11-28T12:00:00+02:00"));
    CHECK(test, offset_is(SUMMER_FROM, "2026-07-12T12:00:00+03:00"));
    CHECK(test, offset_is(1774745999, "2026-03-29T02:59:59+02:00"));
    CHECK(test, offset_is(1774746000, "2026-03-29T04:00:00+03:00"));
}

static void t_texts_refuse_no_room_and_a_time_outside_the_years(ctest_t *test) {
    char out[VIVA_REQUEST_OFFSET_TEXT_BYTES];
    const int64_t refused[] = {0, -5, INT64_MIN, VIVA_REQUEST_UTC_MAX, INT64_MAX};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_U64(test, viva_request_local_text(refused[index], out), 0);
        CHECK_EQ_U64(test, viva_request_offset_text(refused[index], out), 0);
    }
    CHECK_EQ_U64(test, viva_request_local_text(WINTER_FROM, NULL), 0);
    CHECK_EQ_U64(test, viva_request_offset_text(WINTER_FROM, NULL), 0);
}

static void t_start_utc_reads_the_config_or_goes_seven_days_back(ctest_t *test) {
    viva_parse_config config;
    int64_t start = 0;
    memset(&config, 0, sizeof config);
    CHECK(test, viva_request_start_utc(&config, WINTER_NOW, &start));
    CHECK_EQ_I64(test, start, 1795428000);
    CHECK(test, !viva_request_start_utc(&config, VIVA_REQUEST_DEFAULT_HISTORY_S, &start));
    CHECK(test, viva_request_start_utc(&config, VIVA_REQUEST_DEFAULT_HISTORY_S + 1, &start));
    config.start_set = 1;
    CHECK(test, eutime_day_from_text(core_str_from_cstr("2026-10-01"), &config.start_day));
    CHECK(test, viva_request_start_utc(&config, WINTER_NOW, &start));
    CHECK_EQ_I64(test, start, 1790845200);
    CHECK(test, !viva_request_start_utc(NULL, WINTER_NOW, &start));
    CHECK(test, !viva_request_start_utc(&config, WINTER_NOW, NULL));
    CHECK(test, !viva_request_start_utc(&config, 0, &start));
}

CTEST_SUITE("viva_request_text",
            {"local_text_follows_sofia_time_in_winter_and_summer", t_local_text_follows_sofia_time_in_winter_and_summer},
            {"offset_text_carries_the_offset_of_that_moment", t_offset_text_carries_the_offset_of_that_moment},
            {"texts_refuse_no_room_and_a_time_outside_the_years", t_texts_refuse_no_room_and_a_time_outside_the_years},
            {"start_utc_reads_the_config_or_goes_seven_days_back", t_start_utc_reads_the_config_or_goes_seven_days_back})
