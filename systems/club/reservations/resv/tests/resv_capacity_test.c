#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

enum { SPREAD = 16, FILL_BLOBS = RESV_TEXT_POOL / (RESV_BLOB_HEADER + RESV_NOTES_MAX) };

static rvfx_store_t g_st;

static void open_night(void) {
    rvfx_reset(&g_st);
    (void)rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END);
}

static void fold_rows(unsigned from, unsigned to) {
    unsigned resv;
    for (resv = from; resv <= to; resv++) {
        resv_core_t c = rvfx_core(resv, 1, "booth-1", 4, 1290);
        ev_t e = rvfx_ev(RESV_SET, &c, sizeof c);
        rvfx_fold(&g_st, &e);
    }
}

static uint8_t outcome(unsigned facts) {
    uint8_t reason;
    if (facts == 0) return RVFX_NO_FACT;
    reason = rvfx_reason(rvfx_fact(0));
    return reason == RVFX_NO_FACT ? 0 : reason;
}

static uint8_t book_at(unsigned n) {
    char table[RESV_TABLE_BYTES + 1];
    resv_request_t r;
    (void)snprintf(table, sizeof table, "terrace-%u", n);
    r = rvfx_book(1, table, 2, 1290, RESV_T_NAME);
    return outcome(rvfx_send(&g_st, RESV_REQUEST, &r, sizeof r));
}

static void t_the_last_free_record_is_taken_then_a_new_put_is_full(ctest_t *t) {
    resv_core_t c = rvfx_core(RESV_CAP, 1, "booth-1", 4, 1290);
    open_night();
    fold_rows(1, RESV_CAP - 1);
    CHECK_EQ_U64(t, outcome(rvfx_put(&g_st, &c)), 0);
    CHECK_EQ_U64(t, g_st.core.n_records, RESV_CAP);
    c = rvfx_core(RESV_CAP + 1, 1, "booth-1", 4, 1290);
    CHECK_EQ_U64(t, outcome(rvfx_put(&g_st, &c)), RESV_REJECT_FULL);
    c = rvfx_core(7, 1, "booth-1", 5, 1290);
    CHECK_EQ_U64(t, outcome(rvfx_put(&g_st, &c)), 0);
    CHECK_EQ_U64(t, g_st.core.n_dropped, 0);
}

static void t_a_booking_is_full_when_records_and_waiting_bookings_fill_it(ctest_t *t) {
    open_night();
    fold_rows(1, RESV_CAP - 2);
    CHECK_EQ_U64(t, book_at(1), 0);
    CHECK_EQ_U64(t, book_at(2), 0);
    CHECK_EQ_U64(t, book_at(3), RESV_REJECT_FULL);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: busy"), 1);
    CHECK_EQ_U64(t, book_at(4), 0);
}

static uint8_t ask_party(unsigned i) {
    resv_request_t r = rvfx_update(1 + i % SPREAD, RESV_F_PARTY, NULL, 5, 0);
    return outcome(rvfx_send(&g_st, RESV_REQUEST, &r, sizeof r));
}

static uint32_t forgotten_by(unsigned i) {
    resv_change_id_t f;
    if (ask_party(i) != 0 || !ev_get(rvfx_fact(0), rvfx_row(RESV_CHANGE_FORGOTTEN), &f, sizeof f)) return 0;
    return f.change;
}

static void t_a_full_change_table_forgets_applied_then_failed_then_refuses(ctest_t *t) {
    unsigned i;
    open_night();
    fold_rows(1, SPREAD);
    for (i = 1; i < RESV_CHANGES_CAP; i++) CHECK_EQ_U64(t, ask_party(i), 0);
    CHECK_EQ_U64(t, ask_party(RESV_CHANGES_CAP), 0);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_REQUESTED);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 5), 1);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 3), 1);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 7, "website: busy"), 1);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 2, "website: busy"), 1);
    CHECK_EQ_U64(t, forgotten_by(RESV_CHANGES_CAP + 1), 3);
    CHECK_EQ_U64(t, forgotten_by(RESV_CHANGES_CAP + 2), 5);
    CHECK_EQ_U64(t, forgotten_by(RESV_CHANGES_CAP + 3), 2);
    CHECK_EQ_U64(t, forgotten_by(RESV_CHANGES_CAP + 4), 7);
    CHECK_EQ_U64(t, ask_party(RESV_CHANGES_CAP + 5), RESV_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(t, g_st.core.last_change, RESV_CHANGES_CAP + 4);
    CHECK(t, resv_change(&g_st.core, 3) == NULL);
}

static uint8_t ask_party_on(unsigned resv) {
    resv_request_t r = rvfx_update(resv, RESV_F_PARTY, NULL, 5, 0);
    return outcome(rvfx_send(&g_st, RESV_REQUEST, &r, sizeof r));
}

static void t_a_forgotten_failed_change_takes_its_mark_along(ctest_t *t) {
    unsigned i;
    open_night();
    fold_rows(1, SPREAD + 1);
    CHECK_EQ_U64(t, ask_party_on(1), 0);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: busy"), 1);
    CHECK_EQ_U64(t, rvfx_mark(&g_st, 1), RESV_MARK_FAILED);
    for (i = 2; i <= RESV_CHANGES_CAP; i++) CHECK_EQ_U64(t, ask_party_on(2 + i % SPREAD), 0);
    CHECK_EQ_U64(t, rvfx_mark(&g_st, 1), RESV_MARK_FAILED);
    CHECK_EQ_U64(t, ask_party_on(2), 0);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_CHANGE_FORGOTTEN);
    CHECK_EQ_U64(t, rvfx_mark(&g_st, 1), RESV_IN_SYNC);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->last_change, 0);
}

static void fill_pool_with_notes(void) {
    const char *notes = rvfx_fill(RESV_NOTES_MAX, 'n');
    uint8_t id[16];
    unsigned i;
    size_t n = textparts_count(rvfx_str(notes)), k;
    for (i = 1; i <= FILL_BLOBS; i++) {
        rvfx_id(id, 1000 + i);
        for (k = 0; k < n; k++) {
            textparts_part_t p = rvfx_part(id, RESV_TEXT_NOTES, notes, k);
            ev_t e = rvfx_ev(RESV_TEXT_SET, &p, sizeof p);
            rvfx_fold(&g_st, &e);
        }
    }
}

static uint8_t put_name(unsigned resv, const char *name) {
    resv_core_t c = rvfx_core(resv, 1, "booth-1", 4, 1290);
    uint8_t id[16];
    c.texts = RESV_T_NAME;
    (void)rvfx_put(&g_st, &c);
    rvfx_id(id, resv);
    return outcome(rvfx_send_text(&g_st, RESV_PUT_TEXT, id, RESV_TEXT_NAME, name));
}

static void t_the_text_pool_fills_exactly_then_refuses(ctest_t *t) {
    size_t left;
    open_night();
    fill_pool_with_notes();
    left = RESV_TEXT_POOL - g_st.texts.used;
    CHECK_EQ_U64(t, put_name(1, rvfx_fill(left - RESV_BLOB_HEADER + 1, 'm')), RESV_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(t, put_name(1, rvfx_fill(left - RESV_BLOB_HEADER, 'm')), 0);
    CHECK_EQ_U64(t, g_st.texts.used, RESV_TEXT_POOL);
    CHECK_EQ_U64(t, put_name(2, "A"), RESV_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(t, put_name(1, rvfx_fill(left - RESV_BLOB_HEADER - 1, 'q')), 0);
    CHECK_EQ_U64(t, g_st.texts.n_refused, 0);
}

static uint8_t put_text_of(uint8_t field, size_t len) {
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1290);
    uint8_t id[16];
    c.texts = RESV_T_ALL;
    c.status = RESV_CANCELLED;
    (void)rvfx_put(&g_st, &c);
    rvfx_id(id, 1);
    return outcome(rvfx_send_text(&g_st, RESV_PUT_TEXT, id, field, rvfx_fill(len, 'a')));
}

static void t_each_text_limit_is_taken_and_one_byte_more_is_refused(ctest_t *t) {
    static const size_t limits[RESV_TEXT_FIELDS] = {
        RESV_NAME_MAX, RESV_PHONE_MAX, RESV_EMAIL_MAX, RESV_NOTES_MAX, RESV_CANCEL_REASON_MAX,
    };
    uint8_t field;
    open_night();
    for (field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        size_t max = limits[field - 1];
        CHECK_EQ_U64(t, put_text_of(field, max + 1), RESV_REJECT_BAD_TEXT);
        CHECK_EQ_U64(t, put_text_of(field, max), 0);
        CHECK_EQ_U64(t, rvfx_text(&g_st, 1, field).len, max);
    }
}

CTEST_SUITE("resv_capacity",
    {"the_last_free_record_is_taken_then_a_new_put_is_full", t_the_last_free_record_is_taken_then_a_new_put_is_full},
    {"a_booking_is_full_when_records_and_waiting_bookings_fill_it",
     t_a_booking_is_full_when_records_and_waiting_bookings_fill_it},
    {"a_full_change_table_forgets_applied_then_failed_then_refuses",
     t_a_full_change_table_forgets_applied_then_failed_then_refuses},
    {"a_forgotten_failed_change_takes_its_mark_along", t_a_forgotten_failed_change_takes_its_mark_along},
    {"the_text_pool_fills_exactly_then_refuses", t_the_text_pool_fills_exactly_then_refuses},
    {"each_text_limit_is_taken_and_one_byte_more_is_refused", t_each_text_limit_is_taken_and_one_byte_more_is_refused})
