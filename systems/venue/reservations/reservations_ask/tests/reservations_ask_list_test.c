#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"

enum { JSON_BYTES = 512, MANY = 70 };

static const char winter[] = "\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"";

static bool listed_event(const char *arguments, unsigned event, uint8_t with_cancelled, uint32_t offset) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_READ, .target = RESERVATIONS_TARGET_EVENT,
                                      .include_cancelled = with_cancelled, .offset = offset};
    ask_bench_event_id(answered.event, event);
    return ask_bench_answered_is(RESERVATIONS_TOOL_LIST, arguments, &answered, "");
}

static int32_t night_of(const char *date) {
    int32_t night = 0;
    (void)eutime_day_from_text(core_str_from_cstr(date), &night);
    return night;
}

static bool listed_night(const char *arguments, const char *date, uint32_t offset) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_READ, .target = RESERVATIONS_TARGET_NIGHT,
                                      .night = night_of(date), .offset = offset};
    return ask_bench_answered_is(RESERVATIONS_TOOL_LIST, arguments, &answered, "");
}

static const char *at_offset(char *json, const char *target, uint32_t offset) {
    snprintf(json, JSON_BYTES, "{%s,\"offset\":%u}", target, (unsigned)offset);
    return json;
}

static bool put_many(unsigned event, unsigned first, unsigned count) {
    char table[16];
    for (unsigned index = 0; index < count; index++) {
        snprintf(table, sizeof table, "t-%03u", first + index);
        if (ask_bench_reservation(first + index + 1u, event, table, RESERVATIONS_STATUS_ACTIVE) != EVTEST_OK) return false;
    }
    return true;
}

static void t_one_event_lists_each_reservation_with_its_sync_mark(ctest_t *test) {
    CHECK(test, ask_bench_seeded());
    CHECK(test, listed_event("{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}", ASK_BENCH_WINTER, 0, 0));
}

static void t_cancelled_reservations_are_hidden_unless_asked_for(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_seeded());
    CHECK_EQ_I64(test, ask_bench_reservation(3, ASK_BENCH_WINTER, "booth-2", RESERVATIONS_STATUS_CANCELLED), EVTEST_OK);
    snprintf(json, sizeof json, "{%s,\"include_cancelled\":false,\"offset\":1}", winter);
    CHECK(test, listed_event(json, ASK_BENCH_WINTER, 0, 1));
    snprintf(json, sizeof json, "{%s,\"include_cancelled\":false,\"offset\":2}", winter);
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, json, "offset: expected an integer from 0 to 1\n"));
    snprintf(json, sizeof json, "{%s,\"include_cancelled\":true,\"offset\":2}", winter);
    CHECK(test, listed_event(json, ASK_BENCH_WINTER, 1, 2));
}

static void t_a_night_lists_its_events_in_order(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_seeded());
    CHECK_EQ_I64(test, ask_bench_reservation(4, ASK_BENCH_AFTER, "bar-1", RESERVATIONS_STATUS_ACTIVE), EVTEST_OK);
    CHECK(test, listed_night("{\"date\":\"2026-12-05\"}", "2026-12-05", 0));
    CHECK(test, listed_night(at_offset(json, "\"date\":\"2026-12-05\"", 2), "2026-12-05", 2));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, at_offset(json, "\"date\":\"2026-12-05\"", 3),
                                  "offset: expected an integer from 0 to 2\n"));
}

static void t_a_night_without_events_says_so(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_seeded());
    CHECK(test, listed_night("{\"date\":\"2026-12-20\"}", "2026-12-20", 0));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, at_offset(json, "\"date\":\"2026-12-20\"", 1),
                                  "offset: expected an integer from 0 to 0\n"));
}

static void t_an_event_not_in_the_calendar_still_lists_its_reservations(ctest_t *test) {
    CHECK(test, ask_bench_seeded());
    CHECK_EQ_I64(test, ask_bench_reservation(5, 0x70, "bar-2", RESERVATIONS_STATUS_ACTIVE), EVTEST_OK);
    CHECK(test, listed_event("{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e70\"}", 0x70, 0, 0));
    CHECK(test, listed_event("{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e71\"}", 0x71, 0, 0));
}

static void t_a_waiting_booking_counts_for_the_offset(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_seeded());
    CHECK_EQ_I64(test, ask_bench_booking(6, ASK_BENCH_WINTER, 1), EVTEST_OK);
    CHECK(test, listed_event(at_offset(json, winter, 2), ASK_BENCH_WINTER, 0, 2));
}

static void t_a_night_counts_only_known_events(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_seeded());
    CHECK_EQ_I64(test, ask_bench_reservation(8, ASK_BENCH_DRAFT, "bar-3", RESERVATIONS_STATUS_ACTIVE), EVTEST_OK);
    CHECK_EQ_I64(test, ask_bench_reservation(9, ASK_BENCH_GONE, "bar-4", RESERVATIONS_STATUS_ACTIVE), EVTEST_OK);
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, at_offset(json, "\"date\":\"2026-12-05\"", 2),
                                  "offset: expected an integer from 0 to 1\n"));
}

static void t_more_than_a_page_of_one_event_ends_with_the_offset_to_use(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_standard() && put_many(ASK_BENCH_WINTER, 0, MANY));
    CHECK(test, listed_event(at_offset(json, winter, 64), ASK_BENCH_WINTER, 0, 64));
    CHECK(test, listed_event(at_offset(json, winter, 69), ASK_BENCH_WINTER, 0, 69));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, at_offset(json, winter, 70),
                                  "offset: expected an integer from 0 to 69\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\","
                                                          "\"offset\":9223372036854775807}",
                                  "offset: expected an integer from 0 to 69\n"));
}

static void t_the_offset_bound_runs_after_every_format(ctest_t *test) {
    CHECK(test, ask_bench_standard());
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, "{\"offset\":5,\"date\":\"2026-12-05\",\"include_cancelled\":1}",
                                  "include_cancelled: expected true or false\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, "{\"offset\":5,\"date\":\"x\",\"event_id\":\"y\"}",
                                  "event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, "{\"date\":null}", "date: expected YYYY-MM-DD\n"));
    CHECK(test, reserve_ask_bench_refused(RESERVATIONS_TOOL_LIST, "{\"date\":\"2200-01-01\"}", "date: expected YYYY-MM-DD\n"));
    CHECK(test, listed_night("{\"date\":\"2199-12-31\"}", "2199-12-31", 0));
    CHECK(test, listed_night("{\"date\":\"1970-01-01\"}", "1970-01-01", 0));
}

CTEST_SUITE("reservations_ask_list",
            {"one_event_lists_each_reservation_with_its_sync_mark",
             t_one_event_lists_each_reservation_with_its_sync_mark},
            {"cancelled_reservations_are_hidden_unless_asked_for",
             t_cancelled_reservations_are_hidden_unless_asked_for},
            {"a_night_lists_its_events_in_order", t_a_night_lists_its_events_in_order},
            {"a_night_without_events_says_so", t_a_night_without_events_says_so},
            {"an_event_not_in_the_calendar_still_lists_its_reservations",
             t_an_event_not_in_the_calendar_still_lists_its_reservations},
            {"a_waiting_booking_counts_for_the_offset", t_a_waiting_booking_counts_for_the_offset},
            {"a_night_counts_only_known_events", t_a_night_counts_only_known_events},
            {"more_than_a_page_of_one_event_ends_with_the_offset_to_use",
             t_more_than_a_page_of_one_event_ends_with_the_offset_to_use},
            {"the_offset_bound_runs_after_every_format", t_the_offset_bound_runs_after_every_format})
