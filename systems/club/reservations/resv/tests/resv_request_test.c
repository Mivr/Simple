#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

static rvfx_store_t g_st;
static ev_t g_out[2];

static void open_night(void) {
    rvfx_reset(&g_st);
    (void)rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END);
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
}

static uint8_t refused(const resv_request_t *r) {
    uint8_t reason;
    if (rvfx_ask(&g_st, r) != 0) return 0;
    reason = rvfx_reason(rvfx_fact(0));
    return reason;
}

enum {
    KIND_ZERO, KIND_FIVE, NO_TIME, CHANGE_SET, TEXTS_HIGH, NO_RESV, EVENT_SET, LANG_SET, NO_FIELDS, STATUS_FIELD,
    NAME_TEXT, NOTES_WITHOUT_FIELD, TABLE_WITHOUT_FIELD, PARTY_WITHOUT_FIELD, ARRIVAL_WITHOUT_FIELD, UPDATE_FORMS
};

static resv_request_t broken_update(int form) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    switch (form) {
    case KIND_ZERO: r.kind = 0; break;
    case KIND_FIVE: r.kind = 5; break;
    case NO_TIME: r.at_utc = 0; break;
    case CHANGE_SET: r.change = 9; break;
    case TEXTS_HIGH: r.texts = 32; break;
    case NO_RESV: memset(r.resv, 0, 16); break;
    case EVENT_SET: rvfx_event_id(r.event, 1); break;
    case LANG_SET: r.lang[0] = 'e'; r.lang[1] = 'n'; break;
    case NO_FIELDS: r.fields = 0; r.party = 0; break;
    case STATUS_FIELD: r.fields |= RESV_F_STATUS; break;
    case NAME_TEXT: r.texts = RESV_T_NAME; break;
    case NOTES_WITHOUT_FIELD: r.texts = RESV_T_NOTES; break;
    case TABLE_WITHOUT_FIELD: r.table[0] = 'b'; break;
    case PARTY_WITHOUT_FIELD: r.fields = RESV_F_ARRIVAL; r.arrival_min = 1300; break;
    default: r.arrival_min = 1300; break;
    }
    return r;
}

static void t_a_malformed_update_is_bad_field_before_any_other_check(ctest_t *t) {
    resv_request_t r;
    int form;
    open_night();
    for (form = KIND_ZERO; form < UPDATE_FORMS; form++) {
        r = broken_update(form);
        if (form != NO_RESV) rvfx_id(r.resv, 77);
        CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
    }
    CHECK_EQ_U64(t, g_st.core.n_rejected, UPDATE_FORMS);
    CHECK_EQ_U64(t, rvfx_rejected(rvfx_fact(0))->command, RESV_REQUEST);
}

static void t_cancel_reinstate_and_book_masks_must_fit_their_kind(ctest_t *t) {
    resv_request_t r = rvfx_cancel(1);
    open_night();
    r.texts = 0;
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
    r = rvfx_cancel(1);
    r.fields = RESV_F_STATUS | RESV_F_PARTY;
    r.party = 3;
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
    r = rvfx_reinstate(1);
    r.texts = RESV_T_REASON;
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
    r = rvfx_book(1, "booth-9", 3, 1300, RESV_T_EMAIL);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
    r = rvfx_book(1, "booth-9", 3, 1300, RESV_T_NAME | RESV_T_REASON);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
    r = rvfx_book(1, "booth-9", 3, 1300, RESV_T_NAME);
    r.fields = RESV_F_UPDATABLE;
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
    r = rvfx_book(1, "booth-9", 3, 1300, RESV_T_NAME);
    rvfx_id(r.resv, 5);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
    r = rvfx_book(1, "booth-9", 3, 1300, RESV_T_NAME);
    r.lang[0] = 'E';
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_FIELD);
}

static void t_unknown_and_state_rules_come_after_the_shape(ctest_t *t) {
    resv_request_t r = rvfx_update(2, RESV_F_PARTY, NULL, 9, 0);
    open_night();
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_UNKNOWN);
    r = rvfx_reinstate(1);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_NOT_CANCELLED);
    r = rvfx_cancel(1);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    r = rvfx_cancel(1);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_NOT_ACTIVE);
    r = rvfx_update(1, RESV_F_PARTY, NULL, 9, 0);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_NOT_ACTIVE);
    CHECK(t, memcmp(rvfx_rejected(rvfx_fact(0))->id, r.resv, 16) == 0);
}

static void t_a_failed_booking_is_unknown_to_later_requests(ctest_t *t) {
    resv_request_t r = rvfx_book(1, "booth-9", 3, 1300, RESV_T_NAME);
    const resv_request_t *made;
    uint32_t change;
    open_night();
    change = rvfx_ask(&g_st, &r);
    made = rvfx_requested(rvfx_fact(0));
    CHECK_EQ_U64(t, change, 1);
    r = rvfx_cancel(0);
    memcpy(r.resv, made->resv, 16);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, change, "website: guest already booked"), 1);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_UNKNOWN);
}

static void t_party_and_arrival_outside_the_local_ranges_are_refused(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 1, 0);
    open_night();
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_PARTY);
    r = rvfx_update(1, RESV_F_PARTY, NULL, 7, 0);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_PARTY);
    r = rvfx_book(1, "booth-9", 7, 1300, RESV_T_NAME);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_PARTY);
    r = rvfx_update(1, RESV_F_ARRIVAL, NULL, 0, 1440);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_ARRIVAL);
    r = rvfx_update(1, RESV_F_ARRIVAL | RESV_F_PARTY, NULL, 2, 1439);
    CHECK_EQ_U64(t, refused(&r), 0);
    r = rvfx_update(1, RESV_F_PARTY, NULL, 6, 0);
    CHECK_EQ_U64(t, refused(&r), 0);
}

static void t_bad_tables_are_refused(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_TABLE, "", 0, 0);
    open_night();
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_TABLE);
    r.table[0] = (char)0xC3;
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_TABLE);
    memcpy(r.table, "b2\0z", 4);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_TABLE);
    r = rvfx_book(1, "", 3, 1300, RESV_T_NAME);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_BAD_TABLE);
}

static void t_the_event_must_be_known_and_not_ended(ctest_t *t) {
    resv_request_t r = rvfx_book(9, "booth-9", 3, 1300, RESV_T_NAME);
    open_night();
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_NO_EVENT);
    CHECK(t, rvfx_add_draft_event(&g_st, 3));
    r = rvfx_book(3, "booth-9", 3, 1300, RESV_T_NAME);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_NO_EVENT);
    r = rvfx_book(1, "booth-9", 3, 1300, RESV_T_NAME);
    r.at_utc = RVFX_EVENT_END;
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_EVENT_ENDED);
    r.at_utc = RVFX_EVENT_END - 1;
    CHECK_EQ_U64(t, refused(&r), 0);
}

static void t_a_request_on_a_reservation_whose_event_is_gone_has_no_event(ctest_t *t) {
    resv_core_t c = rvfx_core(2, 4, "booth-1", 4, 1290);
    resv_request_t r = rvfx_update(2, RESV_F_PARTY, NULL, 3, 0);
    open_night();
    (void)rvfx_put(&g_st, &c);
    CHECK_EQ_U64(t, refused(&r), RESV_REJECT_NO_EVENT);
}

static void t_requested_carries_the_new_change_and_the_effective_event(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    const resv_request_t *made;
    uint8_t event[16];
    open_night();
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 2);
    made = rvfx_requested(rvfx_fact(0));
    rvfx_event_id(event, 1);
    CHECK(t, memcmp(made->event, event, 16) == 0);
    CHECK(t, memcmp(made->resv, r.resv, 16) == 0);
    CHECK_EQ_U64(t, made->person, RVFX_PERSON);
    CHECK_EQ_I64(t, made->at_utc, RVFX_NOW);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.corr, 77);
    CHECK_EQ_U64(t, g_st.core.last_change, 2);
}

static uint64_t fnv(uint64_t h, const uint8_t *bytes, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= bytes[i];
        h *= 0x100000001b3u;
    }
    return h;
}

static void expected_booking_id(const resv_request_t *made, uint8_t id[16]) {
    resv_request_t zeroed = *made;
    uint64_t h1, h2;
    int i;
    memset(zeroed.resv, 0, 16);
    h1 = fnv(0xcbf29ce484222325u, (const uint8_t *)&zeroed, sizeof zeroed);
    h2 = fnv(h1, (const uint8_t *)&zeroed, sizeof zeroed);
    for (i = 0; i < 8; i++) {
        id[i] = (uint8_t)(h1 >> (56 - 8 * i));
        id[8 + i] = (uint8_t)(h2 >> (56 - 8 * i));
    }
    id[6] = (uint8_t)((id[6] & 0x0F) | 0x80);
    id[8] = (uint8_t)((id[8] & 0x3F) | 0x80);
}

static void t_a_booking_id_is_the_version_8_hash_of_the_request(ctest_t *t) {
    resv_request_t r = rvfx_book(1, "booth-9", 3, 1300, RESV_T_NAME);
    uint8_t want[16], first[16];
    char text[37];
    open_night();
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    memcpy(first, rvfx_requested(rvfx_fact(0))->resv, 16);
    expected_booking_id(rvfx_requested(rvfx_fact(0)), want);
    CHECK(t, memcmp(first, want, 16) == 0);
    CHECK_EQ_U64(t, first[6] >> 4, 8);
    CHECK_EQ_U64(t, first[8] >> 6, 2);
    CHECK_EQ_U64(t, club_id_to_uuid_text(first, text, sizeof text), 36);
    CHECK_EQ_U64(t, text[14], '8');
    r = rvfx_book(1, "booth-8", 3, 1300, RESV_T_NAME);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 2);
    CHECK(t, memcmp(rvfx_requested(rvfx_fact(0))->resv, first, 16) != 0);
}

static void t_a_command_with_a_wrong_version_or_null_slices_yields_nothing(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    ev_t cmd = rvfx_ev(RESV_REQUEST, &r, sizeof r);
    const void *missing[3] = {&g_st.core, NULL, &g_st.cal};
    rx_emit_t emit = {g_out, 0, 2};
    open_night();
    cmd.h.ver = 9;
    CHECK_EQ_U64(t, rvfx_react(&g_st, &cmd, g_out, 2), 0);
    cmd.h.ver = 1;
    resv_react(missing, &cmd, &emit);
    resv_react(NULL, &cmd, &emit);
    CHECK_EQ_U64(t, emit.n, 0);
    CHECK_EQ_U64(t, rvfx_react(&g_st, &cmd, g_out, 0), 1);
}

CTEST_SUITE("resv_request",
    {"a_malformed_update_is_bad_field_before_any_other_check",
     t_a_malformed_update_is_bad_field_before_any_other_check},
    {"cancel_reinstate_and_book_masks_must_fit_their_kind", t_cancel_reinstate_and_book_masks_must_fit_their_kind},
    {"unknown_and_state_rules_come_after_the_shape", t_unknown_and_state_rules_come_after_the_shape},
    {"a_failed_booking_is_unknown_to_later_requests", t_a_failed_booking_is_unknown_to_later_requests},
    {"party_and_arrival_outside_the_local_ranges_are_refused",
     t_party_and_arrival_outside_the_local_ranges_are_refused},
    {"bad_tables_are_refused", t_bad_tables_are_refused},
    {"the_event_must_be_known_and_not_ended", t_the_event_must_be_known_and_not_ended},
    {"a_request_on_a_reservation_whose_event_is_gone_has_no_event",
     t_a_request_on_a_reservation_whose_event_is_gone_has_no_event},
    {"requested_carries_the_new_change_and_the_effective_event",
     t_requested_carries_the_new_change_and_the_effective_event},
    {"a_booking_id_is_the_version_8_hash_of_the_request", t_a_booking_id_is_the_version_8_hash_of_the_request},
    {"a_command_with_a_wrong_version_or_null_slices_yields_nothing",
     t_a_command_with_a_wrong_version_or_null_slices_yields_nothing})
