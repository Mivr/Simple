#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"
#include "tools/convert/venue/tests/venue_resv_kit.h"

enum { NOW = 1767200000, PERSON = 2, CANCELLED = 1767050000 };

static void text_is(ctest_t *test, core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    CHECK_EQ_U64(test, text.len, length);
    if (text.len == length && length > 0) CHECK_EQ_MEM(test, text.ptr, length, expected, length);
}

static void log_outcome(uint16_t type, uint8_t applies, const char *reason) {
    old_resv_outcome_t outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = RESV_KIT_CHANGE;
    outcome.applies = applies;
    memcpy(outcome.reason, reason, strlen(reason));
    kit_log(type, 0, &outcome, sizeof outcome);
}

static void log_request(uint8_t texts) {
    uint32_t corr = kit_log_called(PERSON, NOW);
    uint8_t owner[16];
    resv_kit_part name = {RESERVATIONS_FIELD_NAME, 0, 0, "Mira"};
    resv_kit_change_owner(owner, RESV_KIT_CHANGE);
    resv_kit_requested(corr, 3, texts);
    resv_kit_part_of(OLD_RESV_REQUEST_TEXT_SET, corr, owner, &name);
}

static void t_set_becomes_set_with_its_texts(ctest_t *test) {
    uint8_t owner[16];
    int index;
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE);
    resv_kit_text(1, RESERVATIONS_FIELD_NAME, "Ana");
    resv_kit_text(1, RESERVATIONS_FIELD_PHONE, "+100200");
    CHECK(test, resv_kit_converted());
    index = kit_find(RESERVATIONS_SET, 0);
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_SET), 1);
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_TEXT_SET), 0);
    CHECK_EQ_U64(test, resv_kit_length(index, RESERVATIONS_FIELD_NAME), 3);
    CHECK_EQ_U64(test, resv_kit_length(index, RESERVATIONS_FIELD_PHONE), 7);
    if (index >= 0) CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy + RESERVATIONS_CORE_BYTES, 10, "Ana+100200", 10);
    resv_kit_owner(owner, 1);
    text_is(test, resv_view_text(resv_kit_book(), owner, RESERVATIONS_FIELD_PHONE), "+100200");
}

static void t_cancelled_at_keeps_its_time(ctest_t *test) {
    old_resv_core_t core;
    old_resv_cancelled_t cancelled;
    resv_view_row row;
    resv_kit_core(&core, 2, 0);
    core.status = 2;
    memset(&cancelled, 0, sizeof cancelled);
    memcpy(cancelled.identity, core.identity, sizeof cancelled.identity);
    cancelled.cancelled_utc = CANCELLED;
    CHECK(test, convert_venue_kit_reset());
    kit_log(OLD_RESV_SET, 0, &core, sizeof core);
    kit_log(OLD_RESV_CANCELLED_AT, 0, &cancelled, sizeof cancelled);
    CHECK(test, resv_kit_converted());
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_CANCELLED_AT), 1);
    CHECK(test, resv_view(resv_kit_book(), core.identity, &row));
    CHECK_EQ_I64(test, row.cancelled_utc, CANCELLED);
}

static void t_text_set_alone_becomes_one_text_set(ctest_t *test) {
    reservations_text_set event;
    uint8_t owner[16];
    int index;
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME);
    resv_kit_text(1, RESERVATIONS_FIELD_NAME, "Ana");
    resv_kit_set(2, 0);
    resv_kit_text(1, RESERVATIONS_FIELD_NAME, "Ana Lee");
    CHECK(test, resv_kit_converted());
    index = kit_find(RESERVATIONS_TEXT_SET, 0);
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_TEXT_SET), 1);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.field, RESERVATIONS_FIELD_NAME);
    CHECK_EQ_U64(test, event.text_bytes, 7);
    resv_kit_owner(owner, 1);
    text_is(test, resv_view_text(resv_kit_book(), owner, RESERVATIONS_FIELD_NAME), "Ana Lee");
}

static void t_removed_keeps_its_id(ctest_t *test) {
    old_resv_id_t removed;
    resv_view_row row;
    resv_kit_owner(removed.identity, 1);
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, 0);
    kit_log(OLD_RESV_REMOVED, 0, &removed, sizeof removed);
    CHECK(test, resv_kit_converted());
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_REMOVED), 1);
    CHECK(test, !resv_view(resv_kit_book(), removed.identity, &row));
}

static void t_changed_outside_follows_its_set(ctest_t *test) {
    old_resv_outside_t outside;
    resv_view_row row;
    memset(&outside, 0, sizeof outside);
    resv_kit_owner(outside.identity, 1);
    outside.updated_utc = RESV_KIT_CREATED + 60;
    outside.fields = 2;
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME);
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME);
    kit_log(OLD_RESV_CHANGED_OUTSIDE, 0, &outside, sizeof outside);
    resv_kit_text(1, RESERVATIONS_FIELD_NAME, "Ana");
    CHECK(test, resv_kit_converted());
    CHECK(test, kit_find(RESERVATIONS_CHANGED_OUTSIDE, 0) > kit_find(RESERVATIONS_SET, 1 + kit_find(RESERVATIONS_SET, 0)));
    CHECK(test, resv_view(resv_kit_book(), outside.identity, &row));
    CHECK_EQ_U64(test, row.outside_fields, 2);
    text_is(test, resv_view_text(resv_kit_book(), outside.identity, RESERVATIONS_FIELD_NAME), "Ana");
}

static void t_requested_takes_its_time_from_at_utc(ctest_t *test) {
    reservations_requested event;
    const resv_entry *entry;
    int index;
    CHECK(test, convert_venue_kit_reset());
    log_request(RESERVATIONS_TEXT_BIT_NAME);
    CHECK(test, resv_kit_converted());
    index = kit_find(RESERVATIONS_REQUESTED, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_I64(test, convert_venue_kit_records[index].head.time_us, (int64_t)RESV_KIT_AT * 1000000);
    CHECK_EQ_U64(test, event.change, RESV_KIT_CHANGE);
    CHECK_EQ_U64(test, event.person, PERSON);
    entry = resv_entry_of(resv_kit_book(), RESV_KIT_CHANGE);
    CHECK(test, entry != NULL);
    if (entry != NULL) CHECK_EQ_I64(test, entry->request.at_utc, RESV_KIT_AT);
}

static void t_request_text_set_joins_its_request(ctest_t *test) {
    resv_outbound outbound;
    int index;
    CHECK(test, convert_venue_kit_reset());
    log_request(RESERVATIONS_TEXT_BIT_NAME);
    CHECK(test, resv_kit_converted());
    index = kit_find(RESERVATIONS_REQUESTED, 0);
    CHECK_EQ_U64(test, index >= 0 ? convert_venue_kit_records[index].bytes : 0, RESERVATIONS_REQUESTED_BYTES + 4);
    if (index >= 0) CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy + RESERVATIONS_REQUESTED_BYTES, 4, "Mira", 4);
    CHECK(test, resv_outbound_of(resv_kit_book(), RESV_KIT_CHANGE, &outbound));
    text_is(test, outbound.text[RESERVATIONS_FIELD_NAME - 1], "Mira");
}

static void outcome_case(ctest_t *test, uint16_t type, uint16_t kind, uint8_t state) {
    const resv_entry *entry;
    CHECK(test, convert_venue_kit_reset());
    log_request(RESERVATIONS_TEXT_BIT_NAME);
    log_outcome(type, 1, type == OLD_RESV_FAILED ? "no table" : "");
    CHECK(test, resv_kit_converted());
    CHECK_EQ_I64(test, kit_count(kind), 1);
    entry = resv_entry_of(resv_kit_book(), RESV_KIT_CHANGE);
    CHECK(test, entry != NULL);
    if (entry != NULL) CHECK_EQ_U64(test, entry->state, state);
}

static void t_applied_keeps_its_outcome(ctest_t *test) {
    outcome_case(test, OLD_RESV_APPLIED, RESERVATIONS_APPLIED, RESV_ENTRY_APPLIED);
}

static void t_failed_keeps_its_reason(ctest_t *test) {
    const resv_entry *entry;
    outcome_case(test, OLD_RESV_FAILED, RESERVATIONS_FAILED, RESV_ENTRY_FAILED);
    entry = resv_entry_of(resv_kit_book(), RESV_KIT_CHANGE);
    if (entry != NULL) CHECK_EQ_STR(test, entry->reason, "no table");
}

static void t_change_forgotten_keeps_its_change(ctest_t *test) {
    old_resv_change_id_t forgotten = {RESV_KIT_CHANGE, 0};
    CHECK(test, convert_venue_kit_reset());
    log_request(RESERVATIONS_TEXT_BIT_NAME);
    log_outcome(OLD_RESV_FAILED, 0, "gone");
    kit_log(OLD_RESV_CHANGE_FORGOTTEN, 0, &forgotten, sizeof forgotten);
    CHECK(test, resv_kit_converted());
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_CHANGE_FORGOTTEN), 1);
    CHECK(test, resv_entry_of(resv_kit_book(), RESV_KIT_CHANGE) == NULL);
}

static void t_rejected_maps_its_command(ctest_t *test) {
    old_resv_rejected_t old;
    reservations_rejected event;
    int index;
    memset(&old, 0, sizeof old);
    resv_kit_owner(old.identity, 1);
    old.command = OLD_RESV_PUT + 2;
    old.reason = 14;
    old.field = RESERVATIONS_FIELD_NOTES;
    CHECK(test, convert_venue_kit_reset());
    kit_log(OLD_RESV_REJECTED, 0, &old, sizeof old);
    CHECK(test, resv_kit_converted());
    index = kit_find(RESERVATIONS_REJECTED, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.command, RESERVATIONS_COMMAND_PUT_TEXT);
    CHECK_EQ_U64(test, event.reason, 14);
    CHECK_EQ_U64(test, event.field, RESERVATIONS_FIELD_NOTES);
    CHECK_EQ_U64(test, resv_kit_book()->n_rejected, 1);
}

CTEST_SUITE("venue_reservations", {"set_becomes_set_with_its_texts", t_set_becomes_set_with_its_texts},
            {"cancelled_at_keeps_its_time", t_cancelled_at_keeps_its_time},
            {"text_set_alone_becomes_one_text_set", t_text_set_alone_becomes_one_text_set},
            {"removed_keeps_its_id", t_removed_keeps_its_id},
            {"changed_outside_follows_its_set", t_changed_outside_follows_its_set},
            {"requested_takes_its_time_from_at_utc", t_requested_takes_its_time_from_at_utc},
            {"request_text_set_joins_its_request", t_request_text_set_joins_its_request},
            {"applied_keeps_its_outcome", t_applied_keeps_its_outcome},
            {"failed_keeps_its_reason", t_failed_keeps_its_reason},
            {"change_forgotten_keeps_its_change", t_change_forgotten_keeps_its_change},
            {"rejected_maps_its_command", t_rejected_maps_its_command})
