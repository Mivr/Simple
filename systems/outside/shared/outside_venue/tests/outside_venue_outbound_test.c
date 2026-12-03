#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static outside_venue_outbound out;

static const outside_venue_venue *state(void) {
    return outside_venue_bench_state();
}

static bool ask(unsigned resv, uint32_t change, uint8_t kind, const outside_venue_bench_texts *texts) {
    uint8_t fields = kind == RESERVATIONS_KIND_UPDATE ? RESERVATIONS_CHANGE_PARTY : RESERVATIONS_CHANGE_STATUS;
    reservations_requested request = outside_venue_bench_request(resv, change, kind, fields);
    request.party = 5;
    for (unsigned field = 0; texts != NULL && field < OUTSIDE_VENUE_TEXT_FIELDS; field++) {
        if (texts->text[field] != NULL) request.texts |= (uint8_t)(1u << field);
    }
    return outside_venue_bench_requested(&request, texts);
}

static void t_outbound_change_as_resv_outbound(ctest_t *test) {
    outside_venue_bench_texts guest = {{"Ben Sample", "+000 000 0303", "ben@example.com", "Window seat", NULL}};
    reservations_requested request = outside_venue_bench_request(9, 4, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL);
    request.party = 2;
    request.person = 77;
    request.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE | RESERVATIONS_TEXT_BIT_EMAIL | RESERVATIONS_TEXT_BIT_NOTES;
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_requested(&request, &guest));
    CHECK(test, outside_venue_outbound_of(state(), 4, &out));
    CHECK(test, memcmp(out.request.resv, request.resv, 16) == 0 && memcmp(out.request.event, request.event, 16) == 0);
    CHECK_EQ_STR(test, out.request.table, "booth-1");
    CHECK_EQ_I64(test, out.request.at_utc, BENCH_NOW);
    CHECK_EQ_U64(test, out.request.person, 77);
    CHECK_EQ_U64(test, out.request.change, 4);
    CHECK_EQ_U64(test, out.request.arrival_min, 1320);
    CHECK_EQ_U64(test, out.request.kind, RESERVATIONS_KIND_BOOK);
    CHECK_EQ_U64(test, out.request.fields, RESERVATIONS_CHANGE_FIELDS_ALL);
    CHECK_EQ_U64(test, out.request.party, 2);
    CHECK_EQ_U64(test, out.request.texts, request.texts);
    CHECK(test, memcmp(out.request.lang, "en", 2) == 0);
    for (unsigned field = 0; field < 4; field++) CHECK(test, outside_venue_bench_is(out.text[field], guest.text[field]));
    CHECK_EQ_U64(test, out.text[RESERVATIONS_FIELD_REASON - 1].len, 0);
}

static void t_the_queue_yields_the_oldest_ready_change_first(ctest_t *test) {
    outside_venue_bench_texts reason = {{NULL, NULL, NULL, NULL, "Guest called"}};
    CHECK(test, outside_venue_bench_open());
    CHECK_EQ_U64(test, ask(1, 1, RESERVATIONS_KIND_UPDATE, NULL), 1);
    CHECK_EQ_U64(test, ask(1, 2, RESERVATIONS_KIND_UPDATE, NULL), 1);
    CHECK_EQ_U64(test, ask(2, 3, RESERVATIONS_KIND_CANCEL, &reason), 1);
    CHECK(test, outside_venue_next_outbound(state(), &out));
    CHECK_EQ_U64(test, out.request.change, 1);
    CHECK(test, !outside_venue_outbound_of(state(), 2, &out));
    CHECK_EQ_U64(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 1, 0, "website: table taken"), 1);
    CHECK(test, outside_venue_next_outbound(state(), &out));
    CHECK_EQ_U64(test, out.request.change, 2);
    CHECK(test, outside_venue_outbound_of(state(), 3, &out));
    CHECK_EQ_U64(test, out.request.kind, RESERVATIONS_KIND_CANCEL);
    CHECK(test, outside_venue_bench_is(out.text[RESERVATIONS_FIELD_REASON - 1], "Guest called"));
    CHECK_EQ_U64(test, out.text[RESERVATIONS_FIELD_NAME - 1].len, 0);
    CHECK_EQ_U64(test, outside_venue_next_outbound(NULL, &out), 0);
    CHECK_EQ_U64(test, outside_venue_next_outbound(state(), NULL), 0);
    CHECK_EQ_U64(test, outside_venue_outbound_of(NULL, 3, &out), 0);
    CHECK_EQ_U64(test, outside_venue_outbound_of(state(), 3, NULL), 0);
}

static void t_two_changes_of_one_reservation_go_out_in_order(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    CHECK_EQ_U64(test, ask(1, 1, RESERVATIONS_KIND_UPDATE, NULL), 1);
    CHECK_EQ_U64(test, ask(1, 2, RESERVATIONS_KIND_UPDATE, NULL), 1);
    CHECK(test, outside_venue_next_outbound(state(), &out));
    CHECK_EQ_U64(test, out.request.change, 1);
    CHECK(test, !outside_venue_outbound_of(state(), 2, &out));
    CHECK_EQ_U64(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 1, 1, ""), 1);
    CHECK(test, outside_venue_next_outbound(state(), &out));
    CHECK_EQ_U64(test, out.request.change, 2);
    CHECK_EQ_U64(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 2, 1, ""), 1);
    CHECK(test, !outside_venue_next_outbound(state(), &out));
}

static void t_a_change_with_missing_texts_is_not_handed_out(ctest_t *test) {
    reservations_requested request = outside_venue_bench_request(1, 1, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS);
    request.texts = RESERVATIONS_TEXT_BIT_REASON;
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_requested(&request, NULL));
    CHECK(test, !outside_venue_next_outbound(state(), &out));
    CHECK(test, !outside_venue_outbound_of(state(), 1, &out));
    CHECK(test, outside_venue_entry_of(state(), 1) != NULL);
}

static void t_a_booking_hands_out_its_guest_texts(ctest_t *test) {
    outside_venue_bench_texts guest = {{"Ben Sample", "+000 000 0303", NULL, NULL, NULL}};
    reservations_requested request = outside_venue_bench_request(1, 1, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL);
    request.party = 2;
    request.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE;
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_requested(&request, &guest));
    CHECK(test, outside_venue_next_outbound(state(), &out));
    CHECK_EQ_U64(test, out.request.kind, RESERVATIONS_KIND_BOOK);
    CHECK_EQ_U64(test, out.request.party, 2);
    CHECK(test, outside_venue_bench_is(out.text[RESERVATIONS_FIELD_NAME - 1], "Ben Sample"));
    CHECK(test, outside_venue_bench_is(out.text[RESERVATIONS_FIELD_PHONE - 1], "+000 000 0303"));
}

static void t_an_applied_or_forgotten_change_is_not_handed_out(ctest_t *test) {
    outside_venue_bench_texts reason = {{NULL, NULL, NULL, NULL, "Guest called"}};
    CHECK(test, outside_venue_bench_open());
    CHECK_EQ_U64(test, ask(1, 1, RESERVATIONS_KIND_CANCEL, &reason), 1);
    CHECK_EQ_U64(test, outside_venue_bench_outcome(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 1, 0, ""), 1);
    CHECK(test, !outside_venue_outbound_of(state(), 1, &out));
    CHECK_EQ_U64(test, outside_venue_bench_forgotten(1), 1);
    CHECK(test, !outside_venue_outbound_of(state(), 1, &out));
    CHECK(test, !outside_venue_next_outbound(state(), &out));
}

static void t_texts_a_request_does_not_declare_are_refused(ctest_t *test) {
    outside_venue_bench_texts texts = {{"Stray Name", NULL, NULL, NULL, "Guest called"}};
    reservations_requested request = outside_venue_bench_request(1, 1, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS);
    request.texts = RESERVATIONS_TEXT_BIT_REASON;
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_requested(&request, &texts));
    CHECK_EQ_U64(test, outside_venue_bench_state()->reservations.n_refused, 1);
    CHECK(test, outside_venue_next_outbound(state(), &out));
    CHECK_EQ_U64(test, out.text[RESERVATIONS_FIELD_NAME - 1].len, 0);
    CHECK(test, outside_venue_bench_is(out.text[RESERVATIONS_FIELD_REASON - 1], "Guest called"));
}

CTEST_SUITE("outside_venue_outbound",
    {"outbound_change_as_resv_outbound", t_outbound_change_as_resv_outbound},
    {"the_queue_yields_the_oldest_ready_change_first", t_the_queue_yields_the_oldest_ready_change_first},
    {"two_changes_of_one_reservation_go_out_in_order", t_two_changes_of_one_reservation_go_out_in_order},
    {"a_change_with_missing_texts_is_not_handed_out", t_a_change_with_missing_texts_is_not_handed_out},
    {"a_booking_hands_out_its_guest_texts", t_a_booking_hands_out_its_guest_texts},
    {"an_applied_or_forgotten_change_is_not_handed_out", t_an_applied_or_forgotten_change_is_not_handed_out},
    {"texts_a_request_does_not_declare_are_refused", t_texts_a_request_does_not_declare_are_refused})
