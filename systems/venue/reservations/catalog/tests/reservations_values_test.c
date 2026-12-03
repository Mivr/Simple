#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/catalog/tests/reservations_kit.h"

static void t_put_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_put_entry), 0);
}

static void t_put_cancelled_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_put_cancelled_entry), 0);
}

static void t_drop_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_drop_entry), 0);
}

static void t_apply_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_apply_entry), 0);
}

static void t_fail_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_fail_entry), 0);
}

static void t_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_set_entry), 0);
}

static void t_cancelled_at_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_cancelled_at_entry), 0);
}

static void t_text_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_text_set_entry), 0);
}

static void t_removed_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_removed_entry), 0);
}

static void t_changed_outside_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_changed_outside_entry), 0);
}

static void t_requested_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_requested_entry), 0);
}

static void t_applied_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_applied_entry), 0);
}

static void t_failed_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_failed_entry), 0);
}

static void t_change_forgotten_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_change_forgotten_entry), 0);
}

static void t_rejected_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_rejected_entry), 0);
}

static void t_book_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_book_entry), 0);
}

static void t_update_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_update_entry), 0);
}

static void t_cancel_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_cancel_entry), 0);
}

static void t_reinstate_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_reinstate_entry), 0);
}

static void t_answered_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_answered_entry), 0);
}

static void t_the_baseline_of_every_entry_is_valid(ctest_t *test) {
    for (uint16_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        reservations_kit_payload payload;
        const ev_entry *entry = reservations_kit_own_entry(index);
        reservations_kit_baseline(entry, &payload);
        CHECK_EQ_I64(test, reservations_kit_judge(entry, &payload), EVCAT_VALID);
        CHECK_EQ_U64(test, payload.length, entry->fixed_bytes);
    }
}

static void t_a_nonzero_reserved_byte_is_refused_in_every_entry(ctest_t *test) {
    for (uint16_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        const ev_entry *entry = reservations_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            reservations_kit_payload payload;
            if (entry->fields[field].role != EV_RESERVED) continue;
            reservations_kit_baseline(entry, &payload);
            payload.bytes[entry->fields[field].offset] = 1;
            CHECK_EQ_I64(test, reservations_kit_judge(entry, &payload), EVCAT_NOT_ZERO);
        }
    }
}

static void t_a_tail_that_differs_from_its_parts_is_refused(ctest_t *test) {
    for (uint16_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        reservations_kit_payload payload;
        const ev_entry *entry = reservations_kit_own_entry(index);
        if (entry->tail == EV_TAIL_NONE) continue;
        reservations_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, reservations_kit_judge(entry, &payload), EVCAT_TAIL_MISMATCH);
    }
}

static void t_a_payload_shorter_than_its_fixed_part_is_short(ctest_t *test) {
    for (uint16_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        reservations_kit_payload payload;
        const ev_entry *entry = reservations_kit_own_entry(index);
        reservations_kit_baseline(entry, &payload);
        payload.length = entry->fixed_bytes - 1;
        CHECK_EQ_I64(test, reservations_kit_judge(entry, &payload), EVCAT_SHORT);
    }
}

static void t_put_status_outside_active_and_cancelled_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_put_entry, "status", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_put_entry, "status", 1), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_put_entry, "status", 2), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_put_entry, "status", 3), EVCAT_OUT_OF_RANGE);
}

static void t_a_put_takes_the_mirror_party_and_arrival_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_put_entry, "party", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_put_entry, "party", 255), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_set_entry, "arrival_min", 1799), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_set_entry, "arrival_min", 1800), EVCAT_OUT_OF_RANGE);
}

static void t_requested_holds_only_what_the_old_handler_stored(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_requested_entry, "party", 6), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_requested_entry, "party", 7), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_requested_entry, "arrival_min", 1439), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_requested_entry, "arrival_min", 1440), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_requested_entry, "kind", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_requested_entry, "kind", 5), EVCAT_OUT_OF_RANGE);
}

static void t_a_booking_ask_carries_the_late_values(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_book_entry, "party", 1), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_book_entry, "party", 7), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_book_entry, "arrival_min", 5999), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_book_entry, "arrival_min", 6000), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_update_entry, "party", 255), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_update_entry, "fields", 16), EVCAT_OUT_OF_RANGE);
}

static void t_apply_and_fail_take_kind_zero_as_the_old_commands_did(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_apply_entry, "kind", 0), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_fail_entry, "kind", 0), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_apply_entry, "kind", 4), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_apply_entry, "kind", 5), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_fail_entry, "applies", 2), EVCAT_OUT_OF_RANGE);
}

static void t_rejected_keeps_the_seventeen_reasons(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_rejected_entry, "reason", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_rejected_entry, "reason", 1), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_rejected_entry, "reason", 17), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_rejected_entry, "reason", 18), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_rejected_entry, "command", 8), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_rejected_entry, "command", 9), EVCAT_OUT_OF_RANGE);
}

static void t_answered_outcomes_are_one_to_four(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_answered_entry, "outcome", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_answered_entry, "outcome", 4), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_answered_entry, "outcome", 5), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_answered_entry, "target", 2), EVCAT_VALID);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_answered_entry, "target", 3), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, reservations_kit_with(&reservations_answered_entry, "include_cancelled", 2), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("reservations_values",
            {"put_edges", t_put_edges},
            {"put_cancelled_edges", t_put_cancelled_edges},
            {"drop_edges", t_drop_edges},
            {"apply_edges", t_apply_edges},
            {"fail_edges", t_fail_edges},
            {"set_edges", t_set_edges},
            {"cancelled_at_edges", t_cancelled_at_edges},
            {"text_set_edges", t_text_set_edges},
            {"removed_edges", t_removed_edges},
            {"changed_outside_edges", t_changed_outside_edges},
            {"requested_edges", t_requested_edges},
            {"applied_edges", t_applied_edges},
            {"failed_edges", t_failed_edges},
            {"change_forgotten_edges", t_change_forgotten_edges},
            {"rejected_edges", t_rejected_edges},
            {"book_edges", t_book_edges},
            {"update_edges", t_update_edges},
            {"cancel_edges", t_cancel_edges},
            {"reinstate_edges", t_reinstate_edges},
            {"answered_edges", t_answered_edges},
            {"the_baseline_of_every_entry_is_valid", t_the_baseline_of_every_entry_is_valid},
            {"a_nonzero_reserved_byte_is_refused_in_every_entry", t_a_nonzero_reserved_byte_is_refused_in_every_entry},
            {"a_tail_that_differs_from_its_parts_is_refused", t_a_tail_that_differs_from_its_parts_is_refused},
            {"a_payload_shorter_than_its_fixed_part_is_short", t_a_payload_shorter_than_its_fixed_part_is_short},
            {"put_status_outside_active_and_cancelled_is_refused", t_put_status_outside_active_and_cancelled_is_refused},
            {"a_put_takes_the_mirror_party_and_arrival_ranges", t_a_put_takes_the_mirror_party_and_arrival_ranges},
            {"requested_holds_only_what_the_old_handler_stored", t_requested_holds_only_what_the_old_handler_stored},
            {"a_booking_ask_carries_the_late_values", t_a_booking_ask_carries_the_late_values},
            {"apply_and_fail_take_kind_zero_as_the_old_commands_did", t_apply_and_fail_take_kind_zero_as_the_old_commands_did},
            {"rejected_keeps_the_seventeen_reasons", t_rejected_keeps_the_seventeen_reasons},
            {"answered_outcomes_are_one_to_four", t_answered_outcomes_are_one_to_four})
