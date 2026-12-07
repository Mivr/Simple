#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { GET = MONEY_TOOL_GET_NIGHT_INCOME };

static const char no_event[] = "event_id: no event with this id in the calendar.";
static const char outside[] = "event_id: the event's night is not between 2000-01-01 and 2099-12-31.";
static const char target[] = "{\"event_id\":\"0c000000-0000-4000-8000-000000000001\"}";

static money_venue_venue image;

static calendar_event_set core_at(int64_t start_utc, uint8_t brand) {
    calendar_event_set core = {.start_utc = start_utc, .end_utc = start_utc, .brand = brand, .status = 1};
    (void)bench_identity("0c000000-0000-4000-8000-000000000001", core.event_id);
    return core;
}

static bool stored_core(int64_t start_utc, uint8_t brand) {
    calendar_event_set core = core_at(start_utc, brand);
    return ask_money_bench_reset() && ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core, true) == EVTEST_OK;
}

static void t_a_stored_event_at_extreme_times_is_refused_by_its_night(ctest_t *test) {
    static const int64_t starts[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 946720799, 4102480800, INT64_MAX - 1, INT64_MAX};
    for (size_t index = 0; index < sizeof starts / sizeof starts[0]; index++) {
        CHECK(test, stored_core(starts[index], 1));
        CHECK(test, ask_money_bench_refused(GET, target, outside));
    }
    CHECK(test, stored_core(946720800, 1));
    CHECK(test, bench_night_is(target, MONEY_NIGHT_MIN));
    CHECK(test, stored_core(4102480799, 1));
    CHECK(test, bench_night_is(target, MONEY_NIGHT_MAX));
}

static void t_a_stored_brand_past_its_range_still_has_a_core(ctest_t *test) {
    CHECK(test, stored_core(1796403600, 255));
    CHECK(test, bench_night_is(target, ask_money_bench_night("2026-12-04")));
    CHECK(test, stored_core(1796403600, 0));
    CHECK(test, ask_money_bench_refused(GET, target, no_event));
}

static void t_a_full_calendar_finds_its_last_event(ctest_t *test) {
    memset(&image, 0, sizeof image);
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        image.calendar.events[index].used = 1;
        image.calendar.events[index].core = core_at(1796403600, 1);
        image.calendar.events[index].core.event_id[15] = (uint8_t)(index + 2u);
        image.calendar.events[index].core.event_id[14] = (uint8_t)((index + 2u) >> 8);
    }
    image.calendar.events[MONEY_VENUE_EVENTS_CAP - 1u].core.event_id[14] = 0;
    image.calendar.events[MONEY_VENUE_EVENTS_CAP - 1u].core.event_id[15] = 1;
    image.calendar.n_events = UINT32_MAX;
    image.calendar.n_rejected = UINT32_MAX;
    CHECK(test, ask_money_bench_reset());
    CHECK_EQ_I64(test, evtest_kit_preset(ask_money_bench_kit(), "money.venue", &image, sizeof image), EVTEST_OK);
    CHECK(test, bench_night_is(target, ask_money_bench_night("2026-12-04")));
    image.calendar.events[MONEY_VENUE_EVENTS_CAP - 1u].used = 0;
    CHECK_EQ_I64(test, evtest_kit_preset(ask_money_bench_kit(), "money.venue", &image, sizeof image), EVTEST_OK);
    CHECK(test, ask_money_bench_refused(GET, target, no_event));
}

static void t_the_first_used_entry_of_a_repeated_id_answers(ctest_t *test) {
    memset(&image, 0, sizeof image);
    image.calendar.events[3].used = 1;
    image.calendar.events[3].core = core_at(1796403600, 0);
    image.calendar.events[7].used = 1;
    image.calendar.events[7].core = core_at(1796490000, 1);
    image.calendar.events[9].used = 0;
    image.calendar.events[9].core = core_at(1796576400, 1);
    CHECK(test, ask_money_bench_reset());
    CHECK_EQ_I64(test, evtest_kit_preset(ask_money_bench_kit(), "money.venue", &image, sizeof image), EVTEST_OK);
    CHECK(test, ask_money_bench_refused(GET, target, no_event));
    image.calendar.events[3].core.brand = 2;
    CHECK_EQ_I64(test, evtest_kit_preset(ask_money_bench_kit(), "money.venue", &image, sizeof image), EVTEST_OK);
    CHECK(test, bench_night_is(target, ask_money_bench_night("2026-12-04")));
}

static void t_a_removed_event_is_no_event(ctest_t *test) {
    calendar_drop_event gone;
    CHECK(test, stored_core(1796403600, 1));
    CHECK(test, bench_night_is(target, ask_money_bench_night("2026-12-04")));
    (void)bench_identity("0c000000-0000-4000-8000-000000000001", gone.event_id);
    CHECK_EQ_I64(test, ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &gone, sizeof gone, true), EVTEST_OK);
    CHECK(test, ask_money_bench_refused(GET, target, no_event));
}

CTEST_SUITE("ask_money_stored",
            {"a_stored_event_at_extreme_times_is_refused_by_its_night",
             t_a_stored_event_at_extreme_times_is_refused_by_its_night},
            {"a_stored_brand_past_its_range_still_has_a_core", t_a_stored_brand_past_its_range_still_has_a_core},
            {"a_full_calendar_finds_its_last_event", t_a_full_calendar_finds_its_last_event},
            {"the_first_used_entry_of_a_repeated_id_answers", t_the_first_used_entry_of_a_repeated_id_answers},
            {"a_removed_event_is_no_event", t_a_removed_event_is_no_event})
