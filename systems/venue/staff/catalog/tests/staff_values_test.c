#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/tests/staff_kit.h"

static void t_the_baseline_of_every_entry_is_valid(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        staff_kit_payload payload;
        const ev_entry *entry = staff_kit_own_entry(index);
        staff_kit_baseline(entry, &payload);
        CHECK_EQ_I64(test, staff_kit_judge(entry, &payload), EVCAT_VALID);
        CHECK(test, payload.length >= entry->fixed_bytes);
    }
}

static void t_a_nonzero_reserved_byte_is_refused_in_every_entry(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        const ev_entry *entry = staff_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            staff_kit_payload payload;
            if (entry->fields[field].role != EV_RESERVED) continue;
            staff_kit_baseline(entry, &payload);
            payload.bytes[entry->fields[field].offset] = 1;
            CHECK_EQ_I64(test, staff_kit_judge(entry, &payload), EVCAT_NOT_ZERO);
        }
    }
}

static void t_a_nonzero_reserved_byte_of_a_record_is_refused(ctest_t *test) {
    const ev_entry *entries[] = {&staff_contracts_planned_set_entry, &staff_contracts_approve_entry};
    for (size_t entry = 0; entry < 2; entry++) {
        staff_kit_payload payload;
        staff_kit_baseline(entries[entry], &payload);
        staff_kit_set_records(&payload, entries[entry], 1);
        CHECK_EQ_I64(test, staff_kit_judge(entries[entry], &payload), EVCAT_VALID);
        payload.bytes[entries[entry]->fixed_bytes + 22] = 1;
        CHECK_EQ_I64(test, staff_kit_judge(entries[entry], &payload), EVCAT_NOT_ZERO);
    }
}

static void t_a_tail_that_differs_from_its_parts_is_refused(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        staff_kit_payload payload;
        const ev_entry *entry = staff_kit_own_entry(index);
        if (entry->tail == EV_TAIL_NONE) continue;
        staff_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, staff_kit_judge(entry, &payload), EVCAT_TAIL_MISMATCH);
    }
}

static void t_a_payload_with_a_tail_it_does_not_hold_is_long(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        staff_kit_payload payload;
        const ev_entry *entry = staff_kit_own_entry(index);
        if (entry->tail != EV_TAIL_NONE) continue;
        staff_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, staff_kit_judge(entry, &payload), EVCAT_LONG);
    }
}

static void t_a_payload_shorter_than_its_fixed_part_is_short(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        staff_kit_payload payload;
        const ev_entry *entry = staff_kit_own_entry(index);
        staff_kit_baseline(entry, &payload);
        payload.length = entry->fixed_bytes - 1;
        CHECK_EQ_I64(test, staff_kit_judge(entry, &payload), EVCAT_SHORT);
    }
}

static void t_a_row_names_a_position_and_a_slot_that_exist(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "position", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "position", 32), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "position", 33), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "slot", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "slot", 255), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "flags", 15), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "flags", 16), EVCAT_OUT_OF_RANGE);
}

static void t_pay_is_a_figure_or_none(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "pay_cents", -1), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "pay_cents", -2), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "pay_cents", 1000000), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_row_set_entry, "pay_cents", 1000001), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_position_set_entry, "pay_cents", 1000001), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_put_position_entry, "pay_cents", 2000000), EVCAT_VALID);
}

static void t_a_request_carries_what_the_ask_can_send(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_assign_entry, "fix", 3), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_assign_entry, "fix", 4), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_add_entry, "note_given", 1), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_add_entry, "note_given", 2), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_assign_entry, "slot", 0), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_assign_entry, "note_bytes", 53), EVCAT_LONG);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_approve_entry, "late", 2), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_approve_entry, "row_count", 257), EVCAT_LONG);
}

static void t_a_rejection_keeps_the_old_reasons(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_rejected_entry, "reason", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_rejected_entry, "reason", 18), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_rejected_entry, "reason", 19), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_rejected_entry, "command", 7), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_shifts_rejected_entry, "command", 8), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_rejected_entry, "reason", 7), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_rejected_entry, "reason", 8), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_rejected_entry, "command", 4), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_rejected_entry, "command", 5), EVCAT_OUT_OF_RANGE);
}

static void t_a_contract_holds_what_the_old_reactor_stored(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_contract_set_entry, "contract", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_contract_set_entry, "contract", 64), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_contract_set_entry, "contract", 65), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_contract_set_entry, "kind", 4), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_contract_set_entry, "kind", 5), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_contract_set_entry, "reference_months", 5), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_contract_set_entry, "break_minutes", 61), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_contract_set_entry, "daily_minutes", 481), EVCAT_OUT_OF_RANGE);
}

static void t_an_approval_names_a_month_inside_the_declared_days(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_approved_entry, "month_day", 10956), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_approved_entry, "month_day", 10957), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_approved_entry, "month_day", 47481), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_approved_entry, "month_day", 47482), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_approved_entry, "shifts", 257), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_planned_set_entry, "row_count", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_contracts_planned_set_entry, "index", 256), EVCAT_OUT_OF_RANGE);
}

static void t_an_answer_names_its_outcome_and_its_reason(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_shifts_entry, "outcome", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_shifts_entry, "outcome", 5), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_shifts_entry, "outcome", 6), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_shifts_entry, "reason", 19), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_shifts_entry, "target", 3), EVCAT_VALID);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_shifts_entry, "target", 4), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_shifts_entry, "note_outcome", 5), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_records_entry, "reason", 8), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_records_entry, "part", 3), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, staff_kit_with(&staff_answered_report_entry, "outcome", 6), EVCAT_OUT_OF_RANGE);
}

static void t_raise_refused_names_the_pair_it_ends(ctest_t *test) {
    const ev_entry *entry = &staff_raise_refused_entry;
    CHECK_EQ_STR(test, entry->name, "staff.raise_refused");
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, entry->fixed_bytes, 24);
    CHECK(test, staff_kit_field(entry, "kind") != NULL);
    CHECK_EQ_U64(test, staff_kit_field(entry, "subject")->count, 16);
    CHECK(test, staff_kit_field(entry, "call.ticket.conn") == NULL);
}

static void t_raise_refused_takes_any_kind_and_any_subject(ctest_t *test) {
    staff_kit_payload payload;
    staff_kit_baseline(&staff_raise_refused_entry, &payload);
    for (uint32_t byte = 8; byte < 24; byte++) payload.bytes[byte] = 0xFF;
    staff_kit_set_named(&payload, &staff_raise_refused_entry, "kind", 0xFFFF);
    CHECK_EQ_I64(test, staff_kit_judge(&staff_raise_refused_entry, &payload), EVCAT_VALID);
    staff_kit_set_named(&payload, &staff_raise_refused_entry, "kind", 0);
    CHECK_EQ_I64(test, staff_kit_judge(&staff_raise_refused_entry, &payload), EVCAT_VALID);
    CHECK_EQ_U64(test, staff_raise_refused_entry.field_count, 3);
}

static void t_raise_refused_has_no_range_to_widen_later(ctest_t *test) {
    for (uint16_t field = 0; field < staff_raise_refused_entry.field_count; field++) {
        CHECK(test, !staff_raise_refused_entry.fields[field].bounded);
    }
    CHECK_EQ_U64(test, staff_raise_refused_entry.tail_max_bytes, 0);
}

CTEST_SUITE("staff_values",
            {"the_baseline_of_every_entry_is_valid", t_the_baseline_of_every_entry_is_valid},
            {"a_nonzero_reserved_byte_is_refused_in_every_entry", t_a_nonzero_reserved_byte_is_refused_in_every_entry},
            {"a_nonzero_reserved_byte_of_a_record_is_refused", t_a_nonzero_reserved_byte_of_a_record_is_refused},
            {"a_tail_that_differs_from_its_parts_is_refused", t_a_tail_that_differs_from_its_parts_is_refused},
            {"a_payload_with_a_tail_it_does_not_hold_is_long", t_a_payload_with_a_tail_it_does_not_hold_is_long},
            {"a_payload_shorter_than_its_fixed_part_is_short", t_a_payload_shorter_than_its_fixed_part_is_short},
            {"a_row_names_a_position_and_a_slot_that_exist", t_a_row_names_a_position_and_a_slot_that_exist},
            {"pay_is_a_figure_or_none", t_pay_is_a_figure_or_none},
            {"a_request_carries_what_the_ask_can_send", t_a_request_carries_what_the_ask_can_send},
            {"a_rejection_keeps_the_old_reasons", t_a_rejection_keeps_the_old_reasons},
            {"a_contract_holds_what_the_old_reactor_stored", t_a_contract_holds_what_the_old_reactor_stored},
            {"an_approval_names_a_month_inside_the_declared_days", t_an_approval_names_a_month_inside_the_declared_days},
            {"an_answer_names_its_outcome_and_its_reason", t_an_answer_names_its_outcome_and_its_reason},
            {"raise_refused_names_the_pair_it_ends", t_raise_refused_names_the_pair_it_ends},
            {"raise_refused_takes_any_kind_and_any_subject", t_raise_refused_takes_any_kind_and_any_subject},
            {"raise_refused_has_no_range_to_widen_later", t_raise_refused_has_no_range_to_widen_later})
