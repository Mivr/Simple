#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

static rvfx_store_t g_st, g_twice;

static void fold(rvfx_store_t *st, uint16_t type, const void *payload, size_t n) {
    ev_t e = rvfx_ev(type, payload, n);
    rvfx_fold(st, &e);
}

static void fold_set(rvfx_store_t *st, unsigned resv, uint8_t party, uint8_t texts) {
    resv_core_t c = rvfx_core(resv, 1, "booth-1", party, 1290);
    c.texts = texts;
    fold(st, RESV_SET, &c, sizeof c);
}

static void fold_text(rvfx_store_t *st, uint16_t type, const uint8_t owner[16], uint8_t field, const char *text) {
    size_t n = textparts_count(rvfx_str(text)), i;
    for (i = 0; i < n; i++) {
        textparts_part_t p = rvfx_part(owner, field, text, i);
        fold(st, type, &p, sizeof p);
    }
}

static void fold_requested(rvfx_store_t *st, const resv_request_t *r, uint32_t change) {
    resv_request_t made = *r;
    made.change = change;
    if (made.kind != RESV_BOOK) rvfx_event_id(made.event, 1);
    if (made.kind == RESV_BOOK) rvfx_id(made.resv, 90);
    fold(st, RESV_REQUESTED, &made, sizeof made);
}

static void fold_outcome(rvfx_store_t *st, uint16_t type, uint32_t change, uint8_t applies) {
    const resv_change_t *c = resv_change(&st->core, change);
    resv_outcome_t o = rvfx_outcome(change, type == RESV_FAILED ? "website: no such row" : NULL);
    if (c != NULL) {
        o.kind = c->request.kind;
        o.fields = c->request.fields;
        o.texts = c->request.texts;
        memcpy(o.resv, c->request.resv, 16);
    }
    o.applies = applies;
    fold(st, type, &o, sizeof o);
}

static void t_set_claims_a_record_seen_and_fresh_and_twice_equals_once(ctest_t *t) {
    rvfx_reset(&g_st);
    rvfx_reset(&g_twice);
    fold_set(&g_st, 1, 4, 0);
    fold_set(&g_twice, 1, 4, 0);
    fold_set(&g_twice, 1, 4, 0);
    CHECK_EQ_U64(t, g_st.core.n_records, 1);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->flags, RESV_REC_USED | RESV_REC_SEEN | RESV_REC_FRESH);
    CHECK_EQ_MEM(t, &g_st.core, sizeof g_st.core, &g_twice.core, sizeof g_twice.core);
    fold_set(&g_st, 1, 5, 0);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->flags, RESV_REC_USED | RESV_REC_SEEN);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.party, 5);
}

static void t_cancelled_at_is_stored_and_an_active_set_clears_it(ctest_t *t) {
    resv_cancelled_t c = {{0}, RVFX_NOW - 60};
    rvfx_reset(&g_st);
    fold_set(&g_st, 1, 4, 0);
    rvfx_id(c.id, 1);
    fold(&g_st, RESV_CANCELLED_AT, &c, sizeof c);
    CHECK_EQ_I64(t, rvfx_mirror(&g_st, 1)->cancelled_utc, RVFX_NOW - 60);
    fold_set(&g_st, 1, 5, 0);
    CHECK_EQ_I64(t, rvfx_mirror(&g_st, 1)->cancelled_utc, 0);
    rvfx_id(c.id, 2);
    fold(&g_st, RESV_CANCELLED_AT, &c, sizeof c);
    CHECK_EQ_U64(t, g_st.core.n_records, 1);
}

static void t_text_set_assembles_and_commits_the_text(ctest_t *t) {
    uint8_t id[16];
    const char *notes = rvfx_fill(130, 'n');
    rvfx_reset(&g_st);
    fold_set(&g_st, 1, 4, RESV_T_NAME | RESV_T_NOTES);
    rvfx_id(id, 1);
    fold_text(&g_st, RESV_TEXT_SET, id, RESV_TEXT_NAME, "Mira Example");
    fold_text(&g_st, RESV_TEXT_SET, id, RESV_TEXT_NOTES, notes);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NAME), "Mira Example"));
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NOTES), notes));
    CHECK_EQ_U64(t, g_st.texts.n_blobs, 1);
    CHECK_EQ_U64(t, g_st.texts.used, RESV_BLOB_HEADER + 12 + 130);
    CHECK(t, rvfx_zero(&g_st.texts.stage, sizeof g_st.texts.stage));
}

static void t_a_part_out_of_order_is_refused_and_clears_the_stage(ctest_t *t) {
    uint8_t id[16];
    const char *notes = rvfx_fill(130, 'n');
    textparts_part_t p;
    rvfx_reset(&g_st);
    rvfx_id(id, 1);
    p = rvfx_part(id, RESV_TEXT_NOTES, notes, 0);
    fold(&g_st, RESV_TEXT_SET, &p, sizeof p);
    CHECK_EQ_U64(t, g_st.texts.stage.state.next_part, 1);
    p = rvfx_part(id, RESV_TEXT_NOTES, notes, 2);
    fold(&g_st, RESV_TEXT_SET, &p, sizeof p);
    CHECK_EQ_U64(t, g_st.texts.n_refused, 1);
    CHECK_EQ_U64(t, g_st.texts.stage.state.n_parts, 0);
    CHECK_EQ_U64(t, g_st.texts.used, 0);
}

static void t_removed_zeroes_the_record_and_its_texts(ctest_t *t) {
    resv_id_t gone;
    rvfx_reset(&g_st);
    fold_set(&g_st, 1, 4, RESV_T_NAME);
    rvfx_id(gone.id, 1);
    fold_text(&g_st, RESV_TEXT_SET, gone.id, RESV_TEXT_NAME, "Mira Example");
    fold(&g_st, RESV_REMOVED, &gone, sizeof gone);
    CHECK_EQ_U64(t, g_st.core.n_records, 0);
    CHECK(t, rvfx_mirror(&g_st, 1) == NULL);
    CHECK_EQ_U64(t, g_st.texts.used, 0);
    CHECK_EQ_U64(t, g_st.texts.n_blobs, 0);
}

static void t_set_without_a_text_bit_clears_that_text(ctest_t *t) {
    uint8_t id[16];
    rvfx_reset(&g_st);
    fold_set(&g_st, 1, 4, RESV_T_NAME | RESV_T_PHONE);
    rvfx_id(id, 1);
    fold_text(&g_st, RESV_TEXT_SET, id, RESV_TEXT_NAME, "Mira Example");
    fold_text(&g_st, RESV_TEXT_SET, id, RESV_TEXT_PHONE, "+000 000 0101");
    fold_set(&g_st, 1, 4, RESV_T_NAME);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NAME), "Mira Example"));
    CHECK_EQ_U64(t, rvfx_text(&g_st, 1, RESV_TEXT_PHONE).len, 0);
    CHECK_EQ_U64(t, g_st.texts.used, RESV_BLOB_HEADER + 12);
}

static void t_changed_outside_keeps_the_fields_of_one_outside_update(ctest_t *t) {
    resv_outside_t o;
    rvfx_reset(&g_st);
    fold_set(&g_st, 1, 4, 0);
    memset(&o, 0, sizeof o);
    rvfx_id(o.id, 1);
    o.updated_utc = RVFX_NOW;
    o.fields = RESV_F_PARTY;
    fold(&g_st, RESV_CHANGED_OUTSIDE, &o, sizeof o);
    o.fields = RESV_F_NOTES;
    fold(&g_st, RESV_CHANGED_OUTSIDE, &o, sizeof o);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->outside_fields, RESV_F_PARTY | RESV_F_NOTES);
    o.updated_utc = RVFX_NOW + 60;
    fold(&g_st, RESV_CHANGED_OUTSIDE, &o, sizeof o);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->outside_fields, RESV_F_NOTES);
    CHECK_EQ_I64(t, rvfx_mirror(&g_st, 1)->outside_utc, RVFX_NOW + 60);
}

static void t_requested_claims_a_waiting_entry_and_raises_last_change(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    rvfx_reset(&g_st);
    fold_requested(&g_st, &r, 7);
    fold_requested(&g_st, &r, 3);
    CHECK_EQ_U64(t, g_st.core.last_change, 7);
    CHECK_EQ_U64(t, g_st.core.change[0].state, RESV_CHANGE_WAITING);
    CHECK_EQ_U64(t, g_st.core.change[1].request.change, 3);
    g_twice = g_st;
    fold_requested(&g_twice, &r, 3);
    CHECK_EQ_MEM(t, &g_st.core, sizeof g_st.core, &g_twice.core, sizeof g_twice.core);
}

static void t_request_text_set_fills_the_change_blob(ctest_t *t) {
    resv_request_t r = rvfx_cancel(1);
    uint8_t owner[16];
    rvfx_reset(&g_st);
    fold_requested(&g_st, &r, 1);
    club_id_from_u32(owner, 1);
    fold_text(&g_st, RESV_REQUEST_TEXT_SET, owner, RESV_TEXT_REASON, "Guest called to cancel");
    CHECK_EQ_U64(t, g_st.texts.n_blobs, 1);
    CHECK_EQ_U64(t, g_st.texts.pool[16], RESV_OWNER_CHANGE);
    CHECK_EQ_U64(t, g_st.texts.used, RESV_BLOB_HEADER + 22);
}

static void t_applied_writes_an_update_into_the_mirror_once(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY | RESV_F_NOTES, NULL, 6, 0);
    uint8_t owner[16];
    r.texts = RESV_T_NOTES;
    rvfx_reset(&g_st);
    fold_set(&g_st, 1, 4, 0);
    fold_requested(&g_st, &r, 1);
    club_id_from_u32(owner, 1);
    fold_text(&g_st, RESV_REQUEST_TEXT_SET, owner, RESV_TEXT_NOTES, "Window seat");
    fold_outcome(&g_st, RESV_APPLIED, 1, 1);
    CHECK_EQ_U64(t, resv_change(&g_st.core, 1)->state, RESV_CHANGE_APPLIED);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.party, 6);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.texts, RESV_T_NOTES);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NOTES), "Window seat"));
    CHECK_EQ_U64(t, g_st.texts.n_blobs, 1);
    g_twice = g_st;
    fold_outcome(&g_twice, RESV_APPLIED, 1, 1);
    CHECK_EQ_MEM(t, &g_st, sizeof g_st, &g_twice, sizeof g_twice);
}

static void t_applied_without_applies_only_settles_and_drops_the_texts(ctest_t *t) {
    resv_request_t r = rvfx_cancel(1);
    uint8_t owner[16];
    rvfx_reset(&g_st);
    fold_set(&g_st, 1, 4, 0);
    fold_requested(&g_st, &r, 1);
    club_id_from_u32(owner, 1);
    fold_text(&g_st, RESV_REQUEST_TEXT_SET, owner, RESV_TEXT_REASON, "Guest called to cancel");
    fold_outcome(&g_st, RESV_APPLIED, 1, 0);
    CHECK_EQ_U64(t, resv_change(&g_st.core, 1)->state, RESV_CHANGE_APPLIED);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.status, RESV_ACTIVE);
    CHECK_EQ_U64(t, g_st.texts.used, 0);
}

static void t_applied_cancel_and_reinstate_move_status_and_reason(ctest_t *t) {
    resv_request_t cancel = rvfx_cancel(1), back = rvfx_reinstate(1);
    uint8_t owner[16];
    rvfx_reset(&g_st);
    fold_set(&g_st, 1, 4, RESV_T_NAME);
    fold_requested(&g_st, &cancel, 1);
    club_id_from_u32(owner, 1);
    fold_text(&g_st, RESV_REQUEST_TEXT_SET, owner, RESV_TEXT_REASON, "Guest called to cancel");
    fold_outcome(&g_st, RESV_APPLIED, 1, 1);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.status, RESV_CANCELLED);
    CHECK_EQ_I64(t, rvfx_mirror(&g_st, 1)->cancelled_utc, RVFX_NOW);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_REASON), "Guest called to cancel"));
    fold_requested(&g_st, &back, 2);
    fold_outcome(&g_st, RESV_APPLIED, 2, 1);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.status, RESV_ACTIVE);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.texts, RESV_T_NAME);
    CHECK_EQ_I64(t, rvfx_mirror(&g_st, 1)->cancelled_utc, 0);
    CHECK_EQ_U64(t, g_st.texts.used, 0);
}

static void t_applied_book_creates_a_record_with_used_only(ctest_t *t) {
    resv_request_t r = rvfx_book(1, "terrace-3", 2, 1320, RESV_T_NAME);
    uint8_t owner[16];
    rvfx_reset(&g_st);
    fold_requested(&g_st, &r, 1);
    club_id_from_u32(owner, 1);
    fold_text(&g_st, RESV_REQUEST_TEXT_SET, owner, RESV_TEXT_NAME, "Ben Sample");
    fold_outcome(&g_st, RESV_APPLIED, 1, 1);
    CHECK_EQ_U64(t, g_st.core.n_records, 1);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 90)->flags, RESV_REC_USED);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 90)->core.party, 2);
    CHECK_EQ_I64(t, rvfx_mirror(&g_st, 90)->core.created_utc, RVFX_NOW);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 90, RESV_TEXT_NAME), "Ben Sample"));
    CHECK_EQ_U64(t, g_st.texts.pool[16], RESV_OWNER_RECORD);
}

static void t_failed_copies_the_reason_and_forgotten_frees_the_entry(ctest_t *t) {
    resv_request_t r = rvfx_cancel(1);
    resv_change_id_t f = {1, 0};
    uint8_t owner[16];
    rvfx_reset(&g_st);
    fold_requested(&g_st, &r, 1);
    club_id_from_u32(owner, 1);
    fold_text(&g_st, RESV_REQUEST_TEXT_SET, owner, RESV_TEXT_REASON, "Guest called to cancel");
    fold_outcome(&g_st, RESV_FAILED, 1, 0);
    CHECK_EQ_U64(t, resv_change(&g_st.core, 1)->state, RESV_CHANGE_FAILED);
    CHECK_EQ_STR(t, resv_change(&g_st.core, 1)->reason, "website: no such row");
    CHECK_EQ_U64(t, g_st.texts.n_blobs, 1);
    fold(&g_st, RESV_CHANGE_FORGOTTEN, &f, sizeof f);
    CHECK(t, resv_change(&g_st.core, 1) == NULL);
    CHECK_EQ_U64(t, g_st.texts.used, 0);
    CHECK_EQ_U64(t, g_st.core.last_change, 1);
}

static void t_rejected_counts_and_saturates(ctest_t *t) {
    resv_rejected_t r;
    memset(&r, 0, sizeof r);
    rvfx_reset(&g_st);
    fold(&g_st, RESV_REJECTED, &r, sizeof r);
    CHECK_EQ_U64(t, g_st.core.n_rejected, 1);
    g_st.core.n_rejected = UINT32_MAX;
    fold(&g_st, RESV_REJECTED, &r, sizeof r);
    CHECK_EQ_U64(t, g_st.core.n_rejected, UINT32_MAX);
}

static void t_a_set_or_request_with_no_room_is_dropped_and_counted(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    unsigned i;
    rvfx_reset(&g_st);
    for (i = 1; i <= RESV_CAP; i++) fold_set(&g_st, i, 4, 0);
    CHECK_EQ_U64(t, g_st.core.n_records, RESV_CAP);
    fold_set(&g_st, RESV_CAP + 1, 4, 0);
    CHECK_EQ_U64(t, g_st.core.n_dropped, 1);
    for (i = 1; i <= RESV_CHANGES_CAP; i++) fold_requested(&g_st, &r, i);
    fold_requested(&g_st, &r, RESV_CHANGES_CAP + 1);
    CHECK_EQ_U64(t, g_st.core.n_dropped, 2);
    CHECK_EQ_U64(t, g_st.core.last_change, RESV_CHANGES_CAP);
}

static void t_a_commit_with_no_room_is_refused_and_counted(ctest_t *t) {
    const char *notes = rvfx_fill(RESV_NOTES_MAX, 'n');
    uint8_t id[16];
    unsigned i, blobs = RESV_TEXT_POOL / (RESV_BLOB_HEADER + RESV_NOTES_MAX);
    rvfx_reset(&g_st);
    for (i = 1; i <= blobs; i++) {
        rvfx_id(id, i);
        fold_text(&g_st, RESV_TEXT_SET, id, RESV_TEXT_NOTES, notes);
    }
    CHECK_EQ_U64(t, g_st.texts.used, blobs * (RESV_BLOB_HEADER + RESV_NOTES_MAX));
    rvfx_id(id, blobs + 1);
    fold_text(&g_st, RESV_TEXT_SET, id, RESV_TEXT_NAME, rvfx_fill(RESV_TEXT_POOL - g_st.texts.used - 27, 'x'));
    CHECK_EQ_U64(t, g_st.texts.n_refused, 1);
    CHECK_EQ_U64(t, g_st.texts.n_blobs, blobs);
}

static void t_other_types_wrong_versions_and_null_change_nothing(ctest_t *t) {
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1290);
    ev_t e = rvfx_ev(RESV_SET, &c, sizeof c);
    rvfx_reset(&g_st);
    rvfx_reset(&g_twice);
    e.h.ver = 2;
    rvfx_fold(&g_st, &e);
    e = rvfx_ev(RESV_PUT, &c, sizeof c);
    rvfx_fold(&g_st, &e);
    resv_fold(NULL, &e);
    resv_fold(&g_st.core, NULL);
    resv_texts_fold(NULL, &e);
    resv_texts_fold(&g_st.texts, NULL);
    CHECK_EQ_MEM(t, &g_st, sizeof g_st, &g_twice, sizeof g_twice);
}

CTEST_SUITE("resv_fold",
    {"set_claims_a_record_seen_and_fresh_and_twice_equals_once",
     t_set_claims_a_record_seen_and_fresh_and_twice_equals_once},
    {"cancelled_at_is_stored_and_an_active_set_clears_it", t_cancelled_at_is_stored_and_an_active_set_clears_it},
    {"text_set_assembles_and_commits_the_text", t_text_set_assembles_and_commits_the_text},
    {"a_part_out_of_order_is_refused_and_clears_the_stage", t_a_part_out_of_order_is_refused_and_clears_the_stage},
    {"removed_zeroes_the_record_and_its_texts", t_removed_zeroes_the_record_and_its_texts},
    {"set_without_a_text_bit_clears_that_text", t_set_without_a_text_bit_clears_that_text},
    {"changed_outside_keeps_the_fields_of_one_outside_update",
     t_changed_outside_keeps_the_fields_of_one_outside_update},
    {"requested_claims_a_waiting_entry_and_raises_last_change",
     t_requested_claims_a_waiting_entry_and_raises_last_change},
    {"request_text_set_fills_the_change_blob", t_request_text_set_fills_the_change_blob},
    {"applied_writes_an_update_into_the_mirror_once", t_applied_writes_an_update_into_the_mirror_once},
    {"applied_without_applies_only_settles_and_drops_the_texts",
     t_applied_without_applies_only_settles_and_drops_the_texts},
    {"applied_cancel_and_reinstate_move_status_and_reason", t_applied_cancel_and_reinstate_move_status_and_reason},
    {"applied_book_creates_a_record_with_used_only", t_applied_book_creates_a_record_with_used_only},
    {"failed_copies_the_reason_and_forgotten_frees_the_entry",
     t_failed_copies_the_reason_and_forgotten_frees_the_entry},
    {"rejected_counts_and_saturates", t_rejected_counts_and_saturates},
    {"a_set_or_request_with_no_room_is_dropped_and_counted", t_a_set_or_request_with_no_room_is_dropped_and_counted},
    {"a_commit_with_no_room_is_refused_and_counted", t_a_commit_with_no_room_is_refused_and_counted},
    {"other_types_wrong_versions_and_null_change_nothing", t_other_types_wrong_versions_and_null_change_nothing})
