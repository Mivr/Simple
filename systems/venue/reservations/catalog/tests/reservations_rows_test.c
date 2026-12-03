#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/catalog/tests/reservations_kit.h"

static const char *const text_parts[] = {"name_bytes", "phone_bytes", "email_bytes", "notes_bytes", "reason_bytes"};
static const char *const call_rows[] = {"call.ticket.conn", "call.ticket.person", "call.ticket.tool",
                                        "call.ticket.caller", "call.ticket.reserved", "call.starts",
                                        "call.address.system", "call.address.slot", "call.args_bytes"};

static uint64_t part_caps(const ev_entry *entry) {
    uint64_t sum = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_PART) sum += (uint64_t)entry->fields[index].high;
    }
    return sum;
}

static void largest_payload(const ev_entry *entry, reservations_kit_payload *payload) {
    reservations_kit_baseline(entry, payload);
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_PART) reservations_kit_set(payload, entry, index, entry->fields[index].high);
    }
}

static void t_fixed_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, reservations_put_entry.fixed_bytes, 88);
    CHECK_EQ_U64(test, reservations_set_entry.fixed_bytes, 88);
    CHECK_EQ_U64(test, reservations_put_cancelled_entry.fixed_bytes, 24);
    CHECK_EQ_U64(test, reservations_cancelled_at_entry.fixed_bytes, 24);
    CHECK_EQ_U64(test, reservations_drop_entry.fixed_bytes, 16);
    CHECK_EQ_U64(test, reservations_removed_entry.fixed_bytes, 16);
    CHECK_EQ_U64(test, reservations_apply_entry.fixed_bytes, 72);
    CHECK_EQ_U64(test, reservations_fail_entry.fixed_bytes, 72);
    CHECK_EQ_U64(test, reservations_applied_entry.fixed_bytes, 72);
    CHECK_EQ_U64(test, reservations_failed_entry.fixed_bytes, 72);
    CHECK_EQ_U64(test, reservations_requested_entry.fixed_bytes, 80);
    CHECK_EQ_U64(test, reservations_change_forgotten_entry.fixed_bytes, 8);
    CHECK_EQ_U64(test, reservations_rejected_entry.fixed_bytes, 24);
}

static void t_fixed_sizes_of_the_rest_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, reservations_text_set_entry.fixed_bytes, 24);
    CHECK_EQ_U64(test, reservations_changed_outside_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, reservations_book_entry.fixed_bytes, 80);
    CHECK_EQ_U64(test, reservations_update_entry.fixed_bytes, 72);
    CHECK_EQ_U64(test, reservations_cancel_entry.fixed_bytes, 56);
    CHECK_EQ_U64(test, reservations_reinstate_entry.fixed_bytes, 48);
    CHECK_EQ_U64(test, reservations_answered_entry.fixed_bytes, 104);
}

static void t_texts_of_a_booking_fit_one_tail(ctest_t *test) {
    reservations_kit_payload payload;
    largest_payload(&reservations_book_entry, &payload);
    CHECK_EQ_I64(test, reservations_book_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, reservations_book_entry.tail_max_bytes, 128 + 32 + 128 + 1024);
    CHECK_EQ_U64(test, part_caps(&reservations_book_entry), reservations_book_entry.tail_max_bytes);
    CHECK_EQ_U64(test, payload.length, 80 + 1312);
    CHECK_EQ_I64(test, reservations_kit_judge(&reservations_book_entry, &payload), EVCAT_VALID);
    payload.length += 1;
    CHECK_EQ_I64(test, reservations_kit_judge(&reservations_book_entry, &payload), EVCAT_LONG);
}

static void t_the_parts_of_a_booking_are_name_phone_email_notes(ctest_t *test) {
    const ev_entry *entry = &reservations_book_entry;
    uint16_t parts = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role != EV_TAIL_PART) continue;
        CHECK_EQ_STR(test, entry->fields[index].name, text_parts[parts]);
        parts++;
    }
    CHECK_EQ_U64(test, parts, 4);
}

static void t_the_texts_of_a_record_fit_one_tail(ctest_t *test) {
    const ev_entry *entries[] = {&reservations_put_entry, &reservations_set_entry, &reservations_requested_entry};
    for (size_t entry = 0; entry < 3; entry++) {
        reservations_kit_payload payload;
        largest_payload(entries[entry], &payload);
        CHECK_EQ_U64(test, entries[entry]->tail_max_bytes, 1440);
        CHECK_EQ_U64(test, payload.length, entries[entry]->fixed_bytes + 1440);
        CHECK_EQ_I64(test, reservations_kit_judge(entries[entry], &payload), EVCAT_VALID);
        for (uint16_t part = 0; part < 5; part++) {
            CHECK(test, reservations_kit_field(entries[entry], text_parts[part]) != NULL);
        }
    }
}

static void t_every_tail_equals_the_sum_of_its_part_caps(ctest_t *test) {
    for (uint16_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        const ev_entry *entry = reservations_kit_own_entry(index);
        CHECK_EQ_U64(test, entry->tail_max_bytes, part_caps(entry));
        CHECK_EQ_I64(test, entry->tail, entry->tail_max_bytes == 0 ? EV_TAIL_NONE : EV_TAIL_TEXT);
    }
}

static void t_the_five_asks_start_with_the_call_prefix(ctest_t *test) {
    const ev_entry *asks[] = {&reservations_book_entry, &reservations_update_entry, &reservations_cancel_entry,
                              &reservations_reinstate_entry, &reservations_answered_entry};
    for (size_t ask = 0; ask < 5; ask++) {
        for (size_t row = 0; row < 9; row++) CHECK_EQ_STR(test, asks[ask]->fields[row].name, call_rows[row]);
    }
}

static void t_no_entry_carries_a_when_field(ctest_t *test) {
    for (uint16_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        const ev_entry *entry = reservations_kit_own_entry(index);
        CHECK(test, reservations_kit_field(entry, "at_utc") == NULL);
        CHECK(test, reservations_kit_field(entry, "now_utc") == NULL);
    }
}

static void t_website_times_stay_as_data(ctest_t *test) {
    CHECK(test, reservations_kit_field(&reservations_put_entry, "created_utc") != NULL);
    CHECK(test, reservations_kit_field(&reservations_set_entry, "updated_utc") != NULL);
    CHECK(test, reservations_kit_field(&reservations_put_cancelled_entry, "cancelled_utc") != NULL);
    CHECK(test, reservations_kit_field(&reservations_cancelled_at_entry, "cancelled_utc") != NULL);
    CHECK(test, reservations_kit_field(&reservations_changed_outside_entry, "updated_utc") != NULL);
}

static void t_a_booking_names_no_reservation_and_a_change_names_one(ctest_t *test) {
    CHECK(test, reservations_kit_field(&reservations_book_entry, "reservation") == NULL);
    CHECK(test, reservations_kit_field(&reservations_book_entry, "event") != NULL);
    CHECK(test, reservations_kit_field(&reservations_update_entry, "reservation") != NULL);
    CHECK(test, reservations_kit_field(&reservations_cancel_entry, "reservation") != NULL);
    CHECK(test, reservations_kit_field(&reservations_reinstate_entry, "reservation") != NULL);
}

static void t_every_reserved_row_is_named_reserved(ctest_t *test) {
    for (uint16_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        const ev_entry *entry = reservations_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            if (entry->fields[field].role != EV_RESERVED) continue;
            CHECK(test, strstr(entry->fields[field].name, "reserved") != NULL);
        }
    }
}

CTEST_SUITE("reservations_rows",
            {"fixed_sizes_are_pinned", t_fixed_sizes_are_pinned},
            {"fixed_sizes_of_the_rest_are_pinned", t_fixed_sizes_of_the_rest_are_pinned},
            {"texts_of_a_booking_fit_one_tail", t_texts_of_a_booking_fit_one_tail},
            {"the_parts_of_a_booking_are_name_phone_email_notes", t_the_parts_of_a_booking_are_name_phone_email_notes},
            {"the_texts_of_a_record_fit_one_tail", t_the_texts_of_a_record_fit_one_tail},
            {"every_tail_equals_the_sum_of_its_part_caps", t_every_tail_equals_the_sum_of_its_part_caps},
            {"the_five_asks_start_with_the_call_prefix", t_the_five_asks_start_with_the_call_prefix},
            {"no_entry_carries_a_when_field", t_no_entry_carries_a_when_field},
            {"website_times_stay_as_data", t_website_times_stay_as_data},
            {"a_booking_names_no_reservation_and_a_change_names_one", t_a_booking_names_no_reservation_and_a_change_names_one},
            {"every_reserved_row_is_named_reserved", t_every_reserved_row_is_named_reserved})
