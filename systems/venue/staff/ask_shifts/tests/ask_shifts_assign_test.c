#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"

static char arguments[512];

static const char *on_event(bench_name event, const char *rest) {
    (void)snprintf(arguments, sizeof arguments, "{\"event_id\":\"%s\",%s", bench_uuid_of(event), rest);
    return arguments;
}

static const char *fri(const char *rest) {
    return on_event(BENCH_FRI, rest);
}

static bool seat(bench_name event, uint8_t position, uint8_t slot, uint32_t person) {
    staff_shift_row row = {.position = position, .slot = slot, .person = person, .pay_cents = SHIFTS_NO_PAY};
    return ask_shifts_bench_row(bench_uuid_of(event), &row);
}

static staff_put_shift put_on(bench_name event, uint8_t position, uint8_t slot, uint32_t person) {
    staff_put_shift put = ask_shifts_bench_put(STAFF_TOOL_ASSIGN_SHIFT, bench_uuid_of(event), position, slot);
    put.person = person;
    return put;
}

static bool assigned(const char *call, const staff_put_shift *put) {
    return bench_put_is(STAFF_TOOL_ASSIGN_SHIFT, call, put, NULL);
}

static void t_without_slot_the_first_open_shift_is_taken(ctest_t *test) {
    staff_put_shift first = put_on(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX);
    staff_put_shift second = put_on(BENCH_FRI, BENCH_BARMAN, 2, BENCH_SAM);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, assigned(fri("\"position\":\"barman\",\"person\":1}"), &first));
    CHECK(test, seat(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX));
    CHECK(test, assigned(fri("\"position\":\"barman\",\"person\":2}"), &second));
    CHECK(test, seat(BENCH_FRI, BENCH_BARMAN, 2, BENCH_SAM));
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT, fri("\"position\":\"barman\",\"person\":3}"),
                              "no open barman shift on this event; give slot, or use add_shift\n"));
}

static void t_a_person_is_put_on_the_shift_named(ctest_t *test) {
    staff_put_shift put = put_on(BENCH_FRI, BENCH_BARMAN, 2, BENCH_SAM);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT,
                              "{\"date\":\"2026-12-04\",\"position\":\"barman\",\"slot\":2,\"person\":2}",
                              "2 events on 2026-12-04; give event_id: 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 Velvet Friday; "
                              "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 Late Lounge\n"));
    CHECK(test, assigned(fri("\"position\":\"barman\",\"slot\":2,\"person\":\"SAM@example.com\"}"), &put));
}

static void t_a_shift_held_by_another_is_refused(ctest_t *test) {
    staff_put_shift put = put_on(BENCH_FRI, BENCH_BARMAN, 1, BENCH_SAM);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, seat(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX));
    CHECK(test, assigned(fri("\"position\":\"barman\",\"slot\":1,\"person\":2}"), &put));
}

static void t_an_inactive_or_unknown_person_is_refused(ctest_t *test) {
    staff_put_shift put = put_on(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ROBIN);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, assigned(fri("\"position\":\"barman\",\"person\":5}"), &put));
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT, fri("\"position\":\"barman\",\"person\":\"robin@example.com\"}"),
                              "person: no person with the email robin@example.com\n"));
    put.person = 99;
    CHECK(test, assigned(fri("\"position\":\"barman\",\"person\":99}"), &put));
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT, fri("\"position\":\"barman\",\"person\":\"nobody@example.com\"}"),
                              "person: no person with the email nobody@example.com\n"));
}

static void t_the_held_slot_wins_over_another_open_slot_of_that_position(ctest_t *test) {
    staff_put_shift put = put_on(BENCH_FRI, BENCH_BARMAN, 2, BENCH_ALEX);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, seat(BENCH_FRI, BENCH_BARMAN, 2, BENCH_ALEX));
    CHECK(test, assigned(fri("\"position\":\"barman\",\"person\":1}"), &put));
}

static bool alex_on_barman_and_sam_on_host(void) {
    if (!ask_shifts_bench_scene() || !seat(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX)) return false;
    return seat(BENCH_FRI, BENCH_HOST, 1, BENCH_SAM);
}

static void t_another_position_without_an_open_shift_is_refused_as_twice(ctest_t *test) {
    static const char twice[] = "Refused: Alex Example (#1) is already on barman 1 of this event.\n";
    CHECK(test, alex_on_barman_and_sam_on_host());
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT, fri("\"position\":\"host\",\"person\":1}"), twice));
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT, fri("\"position\":\"door\",\"person\":\"alex@example.com\"}"),
                              twice));
}

static void t_another_person_without_an_open_shift_is_told_there_is_none(ctest_t *test) {
    CHECK(test, alex_on_barman_and_sam_on_host());
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT, fri("\"position\":\"host\",\"person\":3}"),
                              "no open host shift on this event; give slot, or use add_shift\n"));
}

static void t_another_position_with_an_open_shift_is_refused_by_the_reactor(ctest_t *test) {
    staff_put_shift put = put_on(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, seat(BENCH_FRI, BENCH_HOST, 1, BENCH_ALEX));
    CHECK(test, assigned(fri("\"position\":\"barman\",\"person\":1}"), &put));
}

static void t_the_same_call_on_the_only_shift_again_is_unchanged(ctest_t *test) {
    staff_put_shift put = put_on(BENCH_SUN, BENCH_DOOR, 1, BENCH_ALEX);
    staff_shift_row row = {.position = BENCH_DOOR, .slot = 1, .flags = STAFF_ROW_ADDED, .pay_cents = SHIFTS_NO_PAY};
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_row(bench_uuid_of(BENCH_SUN), &row));
    CHECK(test, assigned(on_event(BENCH_SUN, "\"position\":\"door\",\"person\":1}"), &put));
    row.person = BENCH_ALEX;
    CHECK(test, ask_shifts_bench_row(bench_uuid_of(BENCH_SUN), &row));
    CHECK(test, assigned(on_event(BENCH_SUN, "\"position\":\"door\",\"person\":1}"), &put));
}

static void t_times_pay_and_note_change_this_shift_only(ctest_t *test) {
    staff_put_shift put = put_on(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX);
    put.fix = STAFF_FIX_TIMES | STAFF_FIX_PAY;
    put.start_offset = -90;
    put.end_offset = 90;
    put.pay_cents = 8000;
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, bench_put_is(STAFF_TOOL_ASSIGN_SHIFT,
                             fri("\"position\":\"barman\",\"person\":1,\"start_time\":\"20:30\",\"end_time\":\"06:30\","
                                 "\"pay_cents\":8000,\"note\":\"brings the guest list\"}"),
                             &put, "brings the guest list"));
    put = put_on(BENCH_FRI, BENCH_BARMAN, 2, BENCH_SAM);
    put.fix = STAFF_FIX_TIMES | STAFF_FIX_PAY;
    put.start_offset = 360;
    put.end_offset = 60;
    put.pay_cents = SHIFTS_NO_PAY;
    CHECK(test, assigned(fri("\"position\":\"barman\",\"slot\":2,\"person\":2,\"start_time\":\"04:00\","
                             "\"pay_cents\":null}"),
                         &put));
    put = put_on(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX);
    CHECK(test, bench_put_is(STAFF_TOOL_ASSIGN_SHIFT, fri("\"position\":\"barman\",\"slot\":1,\"person\":1,\"note\":\"\"}"),
                             &put, ""));
}

static void t_unassign_by_person_or_by_shift(ctest_t *test) {
    staff_shift_key first = ask_shifts_bench_key(STAFF_TOOL_UNASSIGN_SHIFT, bench_uuid_of(BENCH_FRI), BENCH_BARMAN, 1);
    staff_shift_key second = ask_shifts_bench_key(STAFF_TOOL_UNASSIGN_SHIFT, bench_uuid_of(BENCH_FRI), BENCH_BARMAN, 2);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, seat(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX) && seat(BENCH_FRI, BENCH_BARMAN, 2, BENCH_SAM));
    CHECK(test, bench_key_is(STAFF_TOOL_UNASSIGN_SHIFT, fri("\"person\":1}"), &first));
    CHECK(test, bench_key_is(STAFF_TOOL_UNASSIGN_SHIFT, fri("\"position\":\"BARMAN\",\"slot\":2}"), &second));
    CHECK(test, bench_refused(STAFF_TOOL_UNASSIGN_SHIFT, fri("\"person\":3}"),
                              "Kim Sample (#3) has no shift on this event\n"));
}

static bool drop_fri_from_the_calendar(void) {
    venue_calendar_calendar *image = bench_calendar_image();
    uint8_t identity[STAFF_ID_BYTES];
    if (!bench_uuid(bench_uuid_of(BENCH_FRI), identity)) return false;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (memcmp(image->events[index].core.event_id, identity, sizeof identity) != 0) continue;
        memset(&image->events[index], 0, sizeof image->events[index]);
        image->n_events--;
    }
    return bench_commit();
}

static void t_an_orphan_keeps_its_people_until_unassigned(ctest_t *test) {
    staff_shift_key key = ask_shifts_bench_key(STAFF_TOOL_UNASSIGN_SHIFT, bench_uuid_of(BENCH_FRI), BENCH_BARMAN, 1);
    staff_put_shift put = put_on(BENCH_FRI, BENCH_BARMAN, 1, BENCH_ALEX);
    staff_shift_row row = {.position = BENCH_BARMAN, .slot = 1, .flags = STAFF_ROW_TIMES_FIXED, .person = BENCH_ALEX,
                           .start_offset = -45, .end_offset = 30, .pay_cents = SHIFTS_NO_PAY};
    put.fix = STAFF_FIX_TIMES;
    put.start_offset = -45;
    put.end_offset = 30;
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_row(bench_uuid_of(BENCH_FRI), &row) && drop_fri_from_the_calendar());
    CHECK(test, assigned(fri("\"position\":\"barman\",\"person\":1,\"start_time\":\"03:00\"}"), &put));
    CHECK(test, bench_key_is(STAFF_TOOL_UNASSIGN_SHIFT, fri("\"person\":1}"), &key));
}

CTEST_SUITE("ask_shifts_assign",
            {"without_slot_the_first_open_shift_is_taken", t_without_slot_the_first_open_shift_is_taken},
            {"a_person_is_put_on_the_shift_named", t_a_person_is_put_on_the_shift_named},
            {"a_shift_held_by_another_is_refused", t_a_shift_held_by_another_is_refused},
            {"an_inactive_or_unknown_person_is_refused", t_an_inactive_or_unknown_person_is_refused},
            {"the_held_slot_wins_over_another_open_slot_of_that_position",
             t_the_held_slot_wins_over_another_open_slot_of_that_position},
            {"another_position_without_an_open_shift_is_refused_as_twice",
             t_another_position_without_an_open_shift_is_refused_as_twice},
            {"another_person_without_an_open_shift_is_told_there_is_none",
             t_another_person_without_an_open_shift_is_told_there_is_none},
            {"another_position_with_an_open_shift_is_refused_by_the_reactor",
             t_another_position_with_an_open_shift_is_refused_by_the_reactor},
            {"the_same_call_on_the_only_shift_again_is_unchanged", t_the_same_call_on_the_only_shift_again_is_unchanged},
            {"times_pay_and_note_change_this_shift_only", t_times_pay_and_note_change_this_shift_only},
            {"unassign_by_person_or_by_shift", t_unassign_by_person_or_by_shift},
            {"an_orphan_keeps_its_people_until_unassigned", t_an_orphan_keeps_its_people_until_unassigned})
