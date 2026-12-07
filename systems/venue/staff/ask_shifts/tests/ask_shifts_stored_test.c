#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"

static const char extreme[] = "e0000000-0000-4000-8000-000000000001";
static const char full_text[] = "Refused: the note store is full (512 notes); clear notes with an empty note.\n";
static const char start_text[] = "start_time must lie within a day of the event\n";
static const char end_text[] = "end_time must lie within a day of the event\n";

static bool with_extreme_event(int64_t start_utc, int64_t end_utc) {
    bench_event_spec spec = {extreme, "2026-12-20", 1320, 60, "Extreme", NULL};
    venue_calendar_calendar *image = bench_calendar_image();
    if (!ask_shifts_bench_scene() || !ask_shifts_bench_event(&spec)) return false;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (strcmp(image->events[index].name, "Extreme") != 0) continue;
        image->events[index].core.start_utc = start_utc;
        image->events[index].core.end_utc = end_utc;
    }
    return bench_commit();
}

static bool extreme_refused(const char *rest, const char *text) {
    char call[256];
    (void)snprintf(call, sizeof call, "{\"event_id\":\"%s\",\"position\":\"dj\",%s", extreme, rest);
    return bench_refused(STAFF_TOOL_ADD_SHIFT, call, text);
}

static void t_offset_on_a_stored_event_start_past_the_limit_is_refused(ctest_t *test) {
    CHECK(test, with_extreme_event(INT64_MAX, INT64_MAX));
    CHECK(test, extreme_refused("\"start_time\":\"23:00\"}", start_text));
    CHECK(test, extreme_refused("\"end_time\":\"05:00\"}", end_text));
    CHECK(test, with_extreme_event(INT64_MIN, INT64_MIN));
    CHECK(test, extreme_refused("\"start_time\":\"23:00\"}", start_text));
    CHECK(test, extreme_refused("\"end_time\":\"05:00\"}", end_text));
    CHECK(test, with_extreme_event(INT64_MIN, INT64_MAX));
    CHECK(test, extreme_refused("\"start_time\":\"11:59\",\"end_time\":\"12:00\"}", start_text));
}

static bool start_only_is_put(void) {
    staff_put_shift put = ask_shifts_bench_put(STAFF_TOOL_ADD_SHIFT, extreme, BENCH_DJ, 0);
    char call[256];
    put.fix = STAFF_FIX_TIMES;
    put.start_offset = 0;
    (void)snprintf(call, sizeof call, "{\"event_id\":\"%s\",\"position\":\"dj\",\"start_time\":\"22:00\"}", extreme);
    return bench_put_is(STAFF_TOOL_ADD_SHIFT, call, &put, NULL);
}

static void t_offset_on_a_stored_event_end_past_the_limit_is_refused(ctest_t *test) {
    CHECK(test, with_extreme_event(bench_local("2026-12-20", 1320), INT64_MIN + 1));
    CHECK(test, extreme_refused("\"start_time\":\"22:00\",\"end_time\":\"05:00\"}", end_text));
    CHECK(test, with_extreme_event(bench_local("2026-12-20", 1320), INT64_MAX - 1));
    CHECK(test, extreme_refused("\"end_time\":\"05:00\"}", end_text));
    CHECK(test, start_only_is_put());
}

static bool note_on(unsigned number, uint8_t slot) {
    char event[40];
    (void)snprintf(event, sizeof event, "d4000000-0000-4000-8000-0000000000%02u", number);
    return ask_shifts_bench_note(event, BENCH_DOOR, slot, "invented note");
}

static bool full_notes(void) {
    if (!ask_shifts_bench_scene() || !ask_shifts_bench_note(bench_uuid_of(BENCH_FRI), BENCH_BARMAN, 1, "the first note")) return false;
    for (unsigned number = 0; number < 32u; number++) {
        for (uint8_t slot = 1; slot <= SHIFTS_PER_EVENT; slot++) {
            if ((number != 31u || slot != SHIFTS_PER_EVENT) && !note_on(number, slot)) return false;
        }
    }
    return true;
}

static void t_a_full_note_store_refuses_a_new_note_before_any_change(ctest_t *test) {
    staff_put_shift put = ask_shifts_bench_put(STAFF_TOOL_ASSIGN_SHIFT, bench_uuid_of(BENCH_FRI), BENCH_BARMAN, 1);
    put.person = BENCH_ALEX;
    CHECK(test, full_notes());
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT,
                              "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"person\":1,"
                              "\"note\":\"one more\"}",
                              full_text));
    CHECK(test, bench_refused(STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"door\",\"note\":\"x\"}",
                              full_text));
    CHECK(test, bench_put_is(STAFF_TOOL_ASSIGN_SHIFT,
                             "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\","
                             "\"slot\":1,\"person\":1,\"note\":\"changed note\"}",
                             &put, "changed note"));
    put.slot = 2;
    CHECK(test, bench_put_is(STAFF_TOOL_ASSIGN_SHIFT,
                             "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\","
                             "\"slot\":2,\"person\":1,\"note\":\"\"}",
                             &put, ""));
}

static void t_note_count_on_a_stored_store_past_the_limit_is_refused(ctest_t *test) {
    static shifts_roster roster;
    static bench_book book;
    static const char call_text[] = "{\"date\":\"2026-12-06\",\"position\":\"door\",\"note\":\"x\"}";
    call_request call = ask_shifts_bench_call(STAFF_TOOL_ADD_SHIFT, sizeof call_text - 1u);
    bench_scene_state scene = {.tail = (const unsigned char *)call_text, .tail_bytes = sizeof call_text - 1u,
                               .scratch_bytes = sizeof(ask_shifts_scratch), .roster = &roster};
    uint32_t bytes = 0;
    CHECK(test, ask_shifts_bench_scene());
    memcpy(&roster, evtest_state(&ask_shifts_bench_kit()->bench, "staff.roster", &bytes), sizeof roster);
    scene.calendar = evtest_state(&ask_shifts_bench_kit()->bench, "venue.calendar", &bytes);
    scene.people = evtest_state(&ask_shifts_bench_kit()->bench, "venue.people", &bytes);
    roster.n_notes = UINT32_MAX;
    book.without_state = false;
    bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserved_bytes, STAFF_ANSWERED_SHIFTS_BYTES + sizeof full_text - 2u);
    roster.n_notes = SHIFTS_NOTES_CAP - 1u;
    bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.reserved_kind, STAFF_SHIFTS_ADD);
}

CTEST_SUITE("ask_shifts_stored",
            {"offset_on_a_stored_event_start_past_the_limit_is_refused",
             t_offset_on_a_stored_event_start_past_the_limit_is_refused},
            {"offset_on_a_stored_event_end_past_the_limit_is_refused",
             t_offset_on_a_stored_event_end_past_the_limit_is_refused},
            {"a_full_note_store_refuses_a_new_note_before_any_change",
             t_a_full_note_store_refuses_a_new_note_before_any_change},
            {"note_count_on_a_stored_store_past_the_limit_is_refused",
             t_note_count_on_a_stored_store_past_the_limit_is_refused})
