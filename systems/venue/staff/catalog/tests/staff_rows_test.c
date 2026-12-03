#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/tests/staff_kit.h"

static const char *const call_rows[] = {"call.ticket.conn", "call.ticket.person", "call.ticket.tool",
                                        "call.ticket.caller", "call.ticket.reserved", "call.starts",
                                        "call.address.system", "call.address.slot", "call.args_bytes"};

static void largest_payload(const ev_entry *entry, staff_kit_payload *payload) {
    staff_kit_baseline(entry, payload);
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_PART) staff_kit_set(payload, entry, index, entry->fields[index].high);
        if (entry->fields[index].role == EV_TAIL_COUNT) staff_kit_set_records(payload, entry, (uint32_t)entry->fields[index].high);
    }
}

static void t_fixed_sizes_of_the_requests_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, staff_shifts_put_position_entry.fixed_bytes, 64);
    CHECK_EQ_U64(test, staff_shifts_put_defaults_entry.fixed_bytes, 56);
    CHECK_EQ_U64(test, staff_shifts_assign_entry.fixed_bytes, 72);
    CHECK_EQ_U64(test, staff_shifts_add_entry.fixed_bytes, 72);
    CHECK_EQ_U64(test, staff_shifts_unassign_entry.fixed_bytes, 56);
    CHECK_EQ_U64(test, staff_shifts_remove_entry.fixed_bytes, 56);
    CHECK_EQ_U64(test, staff_contracts_put_entry.fixed_bytes, 72);
    CHECK_EQ_U64(test, staff_contracts_put_role_entry.fixed_bytes, 40);
    CHECK_EQ_U64(test, staff_contracts_approve_entry.fixed_bytes, 56);
}

static void t_fixed_sizes_of_the_facts_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, staff_shifts_position_set_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, staff_shifts_defaults_set_entry.fixed_bytes, 24);
    CHECK_EQ_U64(test, staff_shifts_row_set_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, staff_shifts_row_dropped_entry.fixed_bytes, 24);
    CHECK_EQ_U64(test, staff_shifts_note_set_entry.fixed_bytes, 24);
    CHECK_EQ_U64(test, staff_shifts_event_frozen_entry.fixed_bytes, 48);
    CHECK_EQ_U64(test, staff_shifts_rejected_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, staff_contracts_contract_set_entry.fixed_bytes, 40);
    CHECK_EQ_U64(test, staff_contracts_role_set_entry.fixed_bytes, 8);
    CHECK_EQ_U64(test, staff_contracts_approved_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, staff_contracts_planned_set_entry.fixed_bytes, 8);
    CHECK_EQ_U64(test, staff_contracts_rejected_entry.fixed_bytes, 16);
    CHECK_EQ_U64(test, staff_raise_refused_entry.fixed_bytes, 24);
}

static void t_fixed_sizes_of_the_answers_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, staff_answered_shifts_entry.fixed_bytes, 96);
    CHECK_EQ_U64(test, staff_answered_report_entry.fixed_bytes, 56);
    CHECK_EQ_U64(test, staff_answered_records_entry.fixed_bytes, 64);
}

static void t_no_fixed_part_passes_the_limit_of_the_contract(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        CHECK(test, staff_kit_own_entry(index)->fixed_bytes <= EV_MAX_FIXED_BYTES);
        CHECK(test, staff_kit_own_entry(index)->fixed_bytes % EV_ALIGN == 0);
    }
}

static void t_staged_defaults_fit_one_tail(ctest_t *test) {
    const ev_entry *entries[] = {&staff_shifts_put_defaults_entry, &staff_shifts_defaults_set_entry};
    for (size_t entry = 0; entry < 2; entry++) {
        staff_kit_payload payload;
        largest_payload(entries[entry], &payload);
        CHECK_EQ_I64(test, entries[entry]->tail, EV_TAIL_RECORDS);
        CHECK_EQ_U64(test, entries[entry]->tail_record_bytes, STAFF_LINE_BYTES);
        CHECK_EQ_U64(test, entries[entry]->tail_max_bytes, STAFF_LINES_MAX * STAFF_LINE_BYTES);
        CHECK_EQ_U64(test, payload.length, entries[entry]->fixed_bytes + STAFF_LINES_MAX * STAFF_LINE_BYTES);
        CHECK_EQ_I64(test, staff_kit_judge(entries[entry], &payload), EVCAT_VALID);
        staff_kit_set_records(&payload, entries[entry], STAFF_LINES_MAX + 1);
        CHECK(test, staff_kit_judge(entries[entry], &payload) != EVCAT_VALID);
    }
}

static void t_twelve_lines_of_twelve_shifts_are_one_request(ctest_t *test) {
    CHECK_EQ_U64(test, STAFF_LINES_MAX, 12);
    CHECK_EQ_U64(test, STAFF_LINE_SHIFTS_MAX, 12);
    CHECK_EQ_U64(test, sizeof(staff_default_line), 6);
    CHECK(test, staff_shifts_put_defaults_entry.fixed_bytes + staff_shifts_put_defaults_entry.tail_max_bytes <= 256);
    CHECK(test, staff_shifts_defaults_set_entry.fixed_bytes + staff_shifts_defaults_set_entry.tail_max_bytes <= 256);
}

static void t_the_schedule_of_a_month_fits_one_approval(ctest_t *test) {
    staff_kit_payload payload;
    largest_payload(&staff_contracts_approve_entry, &payload);
    CHECK_EQ_I64(test, staff_contracts_approve_entry.tail, EV_TAIL_RECORDS);
    CHECK_EQ_U64(test, staff_contracts_approve_entry.tail_record_bytes, STAFF_SCHEDULE_ROW_BYTES);
    CHECK_EQ_U64(test, staff_contracts_approve_entry.tail_max_bytes, STAFF_SCHEDULE_ROWS_MAX * STAFF_SCHEDULE_ROW_BYTES);
    CHECK_EQ_U64(test, payload.length, 56 + 256 * 32);
    CHECK_EQ_I64(test, staff_kit_judge(&staff_contracts_approve_entry, &payload), EVCAT_VALID);
    CHECK(test, EV_HEAD_BYTES + payload.length <= EV_MAX_EVENT_BYTES);
    staff_kit_set_records(&payload, &staff_contracts_approve_entry, STAFF_SCHEDULE_ROWS_MAX + 1);
    CHECK(test, staff_kit_judge(&staff_contracts_approve_entry, &payload) != EVCAT_VALID);
}

static void t_a_planned_batch_holds_eight_rows(ctest_t *test) {
    staff_kit_payload payload;
    largest_payload(&staff_contracts_planned_set_entry, &payload);
    CHECK_EQ_U64(test, payload.length, 8 + STAFF_PLANNED_ROWS_MAX * STAFF_SCHEDULE_ROW_BYTES);
    CHECK_EQ_I64(test, staff_kit_judge(&staff_contracts_planned_set_entry, &payload), EVCAT_VALID);
    CHECK_EQ_U64(test, STAFF_SCHEDULE_ROWS_MAX / STAFF_PLANNED_ROWS_MAX, 32);
    staff_kit_set_records(&payload, &staff_contracts_planned_set_entry, STAFF_PLANNED_ROWS_MAX + 1);
    CHECK(test, staff_kit_judge(&staff_contracts_planned_set_entry, &payload) != EVCAT_VALID);
}

static void t_a_note_of_fifty_two_bytes_fits_one_tail(ctest_t *test) {
    const ev_entry *entries[] = {&staff_shifts_assign_entry, &staff_shifts_add_entry, &staff_shifts_note_set_entry};
    for (size_t entry = 0; entry < 3; entry++) {
        staff_kit_payload payload;
        largest_payload(entries[entry], &payload);
        CHECK_EQ_I64(test, entries[entry]->tail, EV_TAIL_TEXT);
        CHECK_EQ_U64(test, entries[entry]->tail_max_bytes, STAFF_NOTE_MAX);
        CHECK_EQ_U64(test, payload.length, entries[entry]->fixed_bytes + STAFF_NOTE_MAX);
        CHECK_EQ_I64(test, staff_kit_judge(entries[entry], &payload), EVCAT_VALID);
        payload.length += 1;
        CHECK_EQ_I64(test, staff_kit_judge(entries[entry], &payload), EVCAT_LONG);
    }
}

static void t_the_requests_and_answers_start_with_the_call_prefix(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        const ev_entry *entry = staff_kit_own_entry(index);
        bool asks = index <= 8 || index >= 22;
        for (size_t row = 0; asks && row < 9; row++) CHECK_EQ_STR(test, entry->fields[row].name, call_rows[row]);
        if (!asks) CHECK(test, staff_kit_field(entry, "call.ticket.conn") == NULL);
    }
}

static void t_no_entry_carries_a_when_field(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        const ev_entry *entry = staff_kit_own_entry(index);
        CHECK(test, staff_kit_field(entry, "since_utc") == NULL);
        CHECK(test, staff_kit_field(entry, "decided_utc") == NULL);
        CHECK(test, staff_kit_field(entry, "at_utc") == NULL);
        CHECK(test, staff_kit_field(entry, "now_utc") == NULL);
    }
}

static void t_event_and_shift_times_stay_as_data(ctest_t *test) {
    CHECK(test, staff_kit_field(&staff_shifts_event_frozen_entry, "start_utc") != NULL);
    CHECK(test, staff_kit_field(&staff_shifts_event_frozen_entry, "end_utc") != NULL);
    CHECK(test, staff_contracts_planned_set_entry.tail_fields != NULL);
    CHECK_EQ_STR(test, staff_contracts_planned_set_entry.tail_fields[0].name, "start_utc");
    CHECK_EQ_STR(test, staff_contracts_planned_set_entry.tail_fields[1].name, "end_utc");
}

static void t_every_reserved_row_is_named_reserved(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        const ev_entry *entry = staff_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            if (entry->fields[field].role != EV_RESERVED) continue;
            CHECK(test, strstr(entry->fields[field].name, "reserved") != NULL);
        }
    }
}

CTEST_SUITE("staff_rows",
            {"fixed_sizes_of_the_requests_are_pinned", t_fixed_sizes_of_the_requests_are_pinned},
            {"fixed_sizes_of_the_facts_are_pinned", t_fixed_sizes_of_the_facts_are_pinned},
            {"fixed_sizes_of_the_answers_are_pinned", t_fixed_sizes_of_the_answers_are_pinned},
            {"no_fixed_part_passes_the_limit_of_the_contract", t_no_fixed_part_passes_the_limit_of_the_contract},
            {"staged_defaults_fit_one_tail", t_staged_defaults_fit_one_tail},
            {"twelve_lines_of_twelve_shifts_are_one_request", t_twelve_lines_of_twelve_shifts_are_one_request},
            {"the_schedule_of_a_month_fits_one_approval", t_the_schedule_of_a_month_fits_one_approval},
            {"a_planned_batch_holds_eight_rows", t_a_planned_batch_holds_eight_rows},
            {"a_note_of_fifty_two_bytes_fits_one_tail", t_a_note_of_fifty_two_bytes_fits_one_tail},
            {"the_requests_and_answers_start_with_the_call_prefix", t_the_requests_and_answers_start_with_the_call_prefix},
            {"no_entry_carries_a_when_field", t_no_entry_carries_a_when_field},
            {"event_and_shift_times_stay_as_data", t_event_and_shift_times_stay_as_data},
            {"every_reserved_row_is_named_reserved", t_every_reserved_row_is_named_reserved})
