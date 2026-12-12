#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

static uint64_t fnv(uint64_t hash, const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        hash ^= bytes[index];
        hash *= 0x100000001b3u;
    }
    return hash;
}

static resv_request request_of(const reservations_requested *made, int64_t at_utc) {
    resv_request request;
    memset(&request, 0, sizeof request);
    memcpy(request.event, made->event, 16);
    memcpy(request.table, made->table, 16);
    memcpy(request.lang, made->lang, 2);
    request.at_utc = at_utc;
    request.person = made->person;
    request.change = made->change;
    request.arrival_min = made->arrival_min;
    request.kind = made->kind;
    request.fields = made->fields;
    request.party = made->party;
    request.texts = made->texts;
    return request;
}

static void expected_identity(const resv_request *request, uint8_t identity[16]) {
    uint64_t first = fnv(0xcbf29ce484222325u, (const uint8_t *)request, sizeof *request);
    uint64_t second = fnv(first, (const uint8_t *)request, sizeof *request);
    for (int index = 0; index < 8; index++) {
        identity[index] = (uint8_t)(first >> (56 - 8 * index));
        identity[8 + index] = (uint8_t)(second >> (56 - 8 * index));
    }
    identity[6] = (uint8_t)((identity[6] & 0x0F) | 0x80);
    identity[8] = (uint8_t)((identity[8] & 0x3F) | 0x80);
}

static void t_requested_carries_the_new_change_and_the_effective_event(ctest_t *test) {
    reservations_requested made;
    uint8_t event[16];
    uint8_t resv[16];
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 1, .fields = RESERVATIONS_CHANGE_PARTY, .party = 5}),
                 EVTEST_OK);
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 1, .fields = RESERVATIONS_CHANGE_PARTY, .party = 4}),
                 EVTEST_OK);
    made = bench_requested(0);
    resv_change_bench_event_id(event, 1);
    resv_change_bench_id(resv, 1);
    CHECK_EQ_U64(test, made.change, 2);
    CHECK_EQ_MEM(test, made.resv, 16, resv, 16);
    CHECK_EQ_MEM(test, made.event, 16, event, 16);
    CHECK_EQ_U64(test, made.person, BENCH_PERSON);
    CHECK_EQ_U64(test, made.kind, RESERVATIONS_KIND_UPDATE);
    CHECK_EQ_U64(test, made.fields, RESERVATIONS_CHANGE_PARTY);
    CHECK_EQ_U64(test, made.party, 4);
    CHECK_EQ_U64(test, bench_last_change(), 2);
}

static void first_and_expected(uint8_t first[16], uint8_t want[16]) {
    reservations_requested made = bench_requested(0);
    resv_request rebuilt = request_of(&made, BENCH_NOW);
    memcpy(first, made.resv, 16);
    expected_identity(&rebuilt, want);
}

static void check_a_new_identity_for_change_two(ctest_t *test, const uint8_t first[16]) {
    reservations_requested made = bench_requested(0);
    CHECK(test, memcmp(made.resv, first, 16) != 0);
    CHECK_EQ_U64(test, made.change, 2);
}

static void t_a_booking_id_is_the_version_8_hash_of_the_request(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
    uint8_t want[16];
    uint8_t first[16];
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    first_and_expected(first, want);
    CHECK_EQ_MEM(test, first, 16, want, 16);
    CHECK_EQ_U64(test, first[6] >> 4, 8);
    CHECK_EQ_U64(test, first[8] >> 6, 2);
    booking.table = "booth-8";
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    check_a_new_identity_for_change_two(test, first);
}

static void t_a_booking_id_follows_the_admission_second_and_the_caller(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
    uint8_t first[16];
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    memcpy(first, bench_requested(0).resv, 16);
    CHECK(test, bench_open_night());
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_NOW) + 1000000);
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    CHECK(test, memcmp(bench_requested(0).resv, first, 16) != 0);
    CHECK(test, bench_open_night());
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_NOW) + 999999);
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_requested(0).resv, 16, first, 16);
}

static void t_created_and_updated_take_the_admission_time(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
    const resv_record *record;
    uint8_t identity[16];
    CHECK(test, bench_open_night());
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_NOW + 17));
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    memcpy(identity, bench_requested(0).resv, 16);
    CHECK_EQ_I64(test, resv_change_bench_apply(1), EVTEST_OK);
    record = bench_mirror_identity(identity);
    CHECK(test, record != NULL);
    CHECK_EQ_I64(test, record->core.created_utc, BENCH_NOW + 17);
    CHECK_EQ_I64(test, record->core.updated_utc, BENCH_NOW + 17);
}

static void t_a_booking_takes_the_admission_time_for_both_stamps(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
    reservations_requested made;
    resv_view_row row;
    CHECK(test, bench_open_night());
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_NOW + 17) + 999999);
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    made = bench_requested(0);
    CHECK(test, resv_view(resv_change_bench_book(), made.resv, &row));
    CHECK_EQ_I64(test, row.core.created_utc, BENCH_NOW + 17);
    CHECK_EQ_I64(test, row.core.updated_utc, BENCH_NOW + 17);
    CHECK_EQ_I64(test, resv_change_bench_book()->entries[0].request.at_utc, BENCH_NOW + 17);
}

static void t_a_cancel_stamps_the_admission_time(ctest_t *test) {
    resv_view_row row;
    uint8_t identity[16];
    CHECK(test, bench_open_night());
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_NOW + 90));
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    resv_change_bench_id(identity, 1);
    CHECK(test, resv_view(resv_change_bench_book(), identity, &row));
    CHECK_EQ_I64(test, row.cancelled_utc, BENCH_NOW + 90);
    CHECK_EQ_U64(test, row.core.status, RESERVATIONS_STATUS_CANCELLED);
}

static void t_the_answer_names_the_change_and_the_reservation(ctest_t *test) {
    reservations_answered answered;
    reservations_requested made;
    call_request call = resv_change_bench_call(RESERVATIONS_TOOL_UPDATE);
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 1, .fields = RESERVATIONS_CHANGE_PARTY, .party = 5}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_outputs(), 2);
    made = bench_requested(0);
    answered = bench_answered(1);
    CHECK_EQ_U64(test, answered.outcome, RESERVATIONS_OUTCOME_REQUESTED);
    CHECK_EQ_U64(test, answered.reason, 0);
    CHECK_EQ_U64(test, answered.field, 0);
    CHECK_EQ_U64(test, answered.change, 1);
    CHECK_EQ_MEM(test, answered.reservation, 16, made.resv, 16);
    CHECK_EQ_MEM(test, answered.event, 16, made.event, 16);
    CHECK_EQ_MEM(test, &answered.call, sizeof answered.call, &call, sizeof call);
    CHECK_EQ_U64(test, answered.text_bytes, 0);
}

static void t_a_booking_answers_with_the_new_identity(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
    reservations_requested made;
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    made = bench_requested(0);
    CHECK_EQ_MEM(test, bench_answered(1).reservation, 16, made.resv, 16);
    CHECK_EQ_U64(test, bench_answered(1).change, 1);
    CHECK_EQ_U64(test, made.kind, RESERVATIONS_KIND_BOOK);
    CHECK_EQ_U64(test, made.fields, RESERVATIONS_CHANGE_FIELDS_ALL);
    CHECK_EQ_U64(test, made.arrival_min, 1290);
    CHECK_EQ_MEM(test, made.lang, 2, "en", 2);
}

static void t_a_booking_carries_its_texts_in_field_order(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira", .phone = "0101", .email = "a@b.c",
                             .notes = "window"};
    reservations_requested made;
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    made = bench_requested(0);
    CHECK_EQ_U64(test, made.texts, 15);
    CHECK_EQ_U64(test, made.name_bytes, 4);
    CHECK_EQ_U64(test, made.phone_bytes, 4);
    CHECK_EQ_U64(test, made.email_bytes, 5);
    CHECK_EQ_U64(test, made.notes_bytes, 6);
    CHECK_EQ_U64(test, made.reason_bytes, 0);
    CHECK_EQ_U64(test, bench_tail_bytes(0) - sizeof made, 19);
    CHECK_EQ_MEM(test, bench_tail(0), 19, "Mira0101a@b.cwindow", 19);
}

static void t_an_update_carries_its_notes_and_a_cancel_its_reason(ctest_t *test) {
    reservations_requested made;
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 1, .fields = RESERVATIONS_CHANGE_NOTES, .notes = "quiet"}),
                 EVTEST_OK);
    made = bench_requested(0);
    CHECK_EQ_U64(test, made.texts, RESERVATIONS_TEXT_BIT_NOTES);
    CHECK_EQ_U64(test, made.notes_bytes, 5);
    CHECK_EQ_MEM(test, bench_tail(0), 5, "quiet", 5);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    made = bench_requested(0);
    CHECK_EQ_U64(test, made.texts, RESERVATIONS_TEXT_BIT_REASON);
    CHECK_EQ_U64(test, made.reason_bytes, 12);
    CHECK_EQ_U64(test, made.fields, RESERVATIONS_CHANGE_STATUS);
}

static void t_a_reinstate_and_an_empty_notes_update_carry_no_text(ctest_t *test) {
    reservations_requested made;
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_update_request(&(bench_update){.reservation = 1, .fields = RESERVATIONS_CHANGE_NOTES, .notes = ""}),
                 EVTEST_OK);
    made = bench_requested(0);
    CHECK_EQ_U64(test, made.texts, 0);
    CHECK_EQ_U64(test, made.fields, RESERVATIONS_CHANGE_NOTES);
    CHECK_EQ_U64(test, bench_tail_bytes(0), sizeof made);
}

static void t_the_outputs_come_in_order_and_the_answer_is_last(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_outputs(), 2);
    CHECK_EQ_U64(test, resv_change_bench_kind(0), RESERVATIONS_REQUESTED);
    CHECK_EQ_U64(test, resv_change_bench_wakes(), 1);
    CHECK_EQ_U64(test, resv_change_bench_kind(1), RESERVATIONS_ANSWERED);
    CHECK_EQ_I64(test, bench_reinstate_request(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_requested(0).kind, RESERVATIONS_KIND_REINSTATE);
    CHECK_EQ_U64(test, bench_requested(0).change, 2);
}

static void t_a_requested_change_waits_in_the_book(ctest_t *test) {
    const resv_entry *entry;
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    entry = resv_entry_of(resv_change_bench_book(), 1);
    CHECK(test, entry != NULL);
    CHECK_EQ_U64(test, entry->state, RESV_ENTRY_WAITING);
    CHECK_EQ_U64(test, entry->request.kind, RESERVATIONS_KIND_CANCEL);
    CHECK_EQ_U64(test, resv_entry_of(resv_change_bench_book(), 2) == NULL, 1);
}

CTEST_SUITE("resv_change_requested",
            {"requested_carries_the_new_change_and_the_effective_event", t_requested_carries_the_new_change_and_the_effective_event},
            {"a_booking_id_is_the_version_8_hash_of_the_request", t_a_booking_id_is_the_version_8_hash_of_the_request},
            {"a_booking_id_follows_the_admission_second_and_the_caller", t_a_booking_id_follows_the_admission_second_and_the_caller},
            {"created_and_updated_take_the_admission_time", t_created_and_updated_take_the_admission_time},
            {"a_booking_takes_the_admission_time_for_both_stamps", t_a_booking_takes_the_admission_time_for_both_stamps},
            {"a_cancel_stamps_the_admission_time", t_a_cancel_stamps_the_admission_time},
            {"the_answer_names_the_change_and_the_reservation", t_the_answer_names_the_change_and_the_reservation},
            {"a_booking_answers_with_the_new_identity", t_a_booking_answers_with_the_new_identity},
            {"a_booking_carries_its_texts_in_field_order", t_a_booking_carries_its_texts_in_field_order},
            {"an_update_carries_its_notes_and_a_cancel_its_reason", t_an_update_carries_its_notes_and_a_cancel_its_reason},
            {"a_reinstate_and_an_empty_notes_update_carry_no_text", t_a_reinstate_and_an_empty_notes_update_carry_no_text},
            {"the_outputs_come_in_order_and_the_answer_is_last", t_the_outputs_come_in_order_and_the_answer_is_last},
            {"a_requested_change_waits_in_the_book", t_a_requested_change_waits_in_the_book})
