#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/venue/tests/venue_staff_kit.h"

static void start(ctest_t *test) {
    CHECK(test, convert_venue_kit_reset());
    st_use();
}

static void t_position_set_keeps_its_layout(ctest_t *test) {
    old_shifts_position_t old = {2, {0, 0, 0}, 1500, "Barback"};
    staff_position event;
    int index;
    start(test);
    kit_log(OLD_SHIFTS_POSITION_SET, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_POSITION_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof event);
    CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy, sizeof old, &old, sizeof old);
}

static void t_row_set_keeps_its_layout(ctest_t *test) {
    old_shifts_row_set_t old;
    int index;
    memset(&old, 0, sizeof old);
    st_event(old.event, 4);
    old.row = (old_shifts_row_t){2, 3, STAFF_ROW_ADDED, 0, 9, -30, 600, 2500};
    start(test);
    kit_log(OLD_SHIFTS_ROW_SET, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_ROW_SET, 0);
    CHECK(test, index >= 0);
    if (index >= 0) CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy, sizeof old, &old, sizeof old);
}

static void t_row_dropped_widens_its_reserved_bytes(ctest_t *test) {
    old_shifts_key_t old;
    staff_row_drop event;
    int index;
    memset(&old, 0, sizeof old);
    st_event(old.event, 4);
    old.position = 2;
    old.slot = 3;
    start(test);
    kit_log(OLD_SHIFTS_ROW_DROPPED, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_ROW_DROPPED, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof event);
    CHECK_EQ_MEM(test, event.event, 16, old.event, 16);
    CHECK_EQ_U64(test, event.position, 2);
    CHECK_EQ_U64(test, event.slot, 3);
}

static void t_note_set_becomes_a_text_tail(ctest_t *test) {
    old_shifts_note_t old;
    staff_note event;
    int index;
    memset(&old, 0, sizeof old);
    st_event(old.event, 4);
    old.position = 2;
    old.slot = 3;
    memcpy(old.text, "Bring keys", 10);
    start(test);
    kit_log(OLD_SHIFTS_NOTE_SET, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_NOTE_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.note_bytes, 10);
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof event + 10);
    CHECK_EQ_MEM(test, st_tail(index, sizeof event), 10, "Bring keys", 10);
}

static void t_a_full_note_keeps_all_its_bytes(ctest_t *test) {
    old_shifts_note_t old;
    int index;
    memset(&old, 0, sizeof old);
    st_event(old.event, 4);
    old.position = 1;
    old.slot = 1;
    memset(old.text, 'n', sizeof old.text);
    start(test);
    kit_log(OLD_SHIFTS_NOTE_SET, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_NOTE_SET, 0);
    CHECK(test, index >= 0);
    if (index >= 0) CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof(staff_note) + OLD_STAFF_NOTE_BYTES);
}

static void t_event_frozen_keeps_its_layout(ctest_t *test) {
    old_shifts_frozen_t old;
    int index;
    memset(&old, 0, sizeof old);
    st_event(old.event, 4);
    st_event(old.series, 5);
    old.start_utc = ST_SINCE;
    old.end_utc = ST_SINCE + 7200;
    start(test);
    kit_log(OLD_SHIFTS_EVENT_FROZEN, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_EVENT_FROZEN, 0);
    CHECK(test, index >= 0);
    if (index >= 0) CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy, sizeof old, &old, sizeof old);
}

static void log_rejected(uint16_t command) {
    old_shifts_rejected_t old;
    memset(&old, 0, sizeof old);
    st_event(old.subject, 4);
    old.command = command;
    old.reason = STAFF_SHIFT_REASON_TAKEN;
    old.position = 2;
    old.slot = 3;
    old.person = 6;
    kit_log(OLD_SHIFTS_REJECTED, 0, &old, sizeof old);
}

static void t_rejected_maps_its_eight_commands_to_seven(ctest_t *test) {
    static const uint16_t WANT[8] = {1, 2, 2, 3, 4, 5, 6, 7};
    staff_shift_refusal event;
    int index = -1;
    start(test);
    for (uint16_t command = 0; command < 8; command++) log_rejected((uint16_t)(OLD_SHIFTS_PUT_POSITION + command));
    CHECK(test, st_converted());
    for (int number = 0; number < 8; number++) {
        index = kit_find(STAFF_SHIFTS_REJECTED, index + 1);
        CHECK(test, index >= 0);
        if (index < 0) return;
        memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
        CHECK_EQ_U64(test, event.command, WANT[number]);
        CHECK_EQ_U64(test, event.reason, STAFF_SHIFT_REASON_TAKEN);
        CHECK_EQ_U64(test, event.person, 6);
        CHECK_EQ_U64(test, event.slot, 3);
    }
}

static void t_an_unknown_shift_command_stops(ctest_t *test) {
    convert_report report;
    start(test);
    log_rejected(OLD_SHIFTS_PUT_NOTE + 1);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, OLD_SHIFTS_REJECTED);
    start(test);
    log_rejected(OLD_SHIFTS_PUT_POSITION - 1);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
}

static void t_a_called_shift_fact_takes_the_call_time(ctest_t *test) {
    old_shifts_position_t old = {2, {0, 0, 0}, 1500, "Barback"};
    uint32_t corr;
    int index;
    start(test);
    corr = kit_log_called(3, ST_NOW);
    kit_log(OLD_SHIFTS_POSITION_SET, corr, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_SHIFTS_POSITION_SET, 0);
    CHECK(test, index >= 0);
    if (index >= 0) CHECK_EQ_I64(test, convert_venue_kit_records[index].head.time_us, (int64_t)ST_NOW * 1000000);
}

CTEST_SUITE("venue_staff", {"position_set_keeps_its_layout", t_position_set_keeps_its_layout},
            {"row_set_keeps_its_layout", t_row_set_keeps_its_layout},
            {"row_dropped_widens_its_reserved_bytes", t_row_dropped_widens_its_reserved_bytes},
            {"note_set_becomes_a_text_tail", t_note_set_becomes_a_text_tail},
            {"a_full_note_keeps_all_its_bytes", t_a_full_note_keeps_all_its_bytes},
            {"event_frozen_keeps_its_layout", t_event_frozen_keeps_its_layout},
            {"rejected_maps_its_eight_commands_to_seven", t_rejected_maps_its_eight_commands_to_seven},
            {"an_unknown_shift_command_stops", t_an_unknown_shift_command_stops},
            {"a_called_shift_fact_takes_the_call_time", t_a_called_shift_fact_takes_the_call_time})
