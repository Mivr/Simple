#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

static rfx_store_t g_st, g_before;

static ev_t opened(uint32_t id, uint32_t author, uint16_t title_len, uint16_t body_len) {
    requests_open_t o = rfx_open(author, REQUESTS_BUG, title_len, body_len);
    o.id = id;
    return rfx_ev(REQUESTS_OPENED, &o, sizeof o);
}

static ev_t part_fact(uint16_t type, uint8_t field, uint32_t owner, const char *text, size_t part) {
    textparts_part_t p = rfx_part(field, owner, text, part);
    return rfx_ev(type, &p, sizeof p);
}

static ev_t commented(uint32_t id, uint32_t request, uint16_t len) {
    requests_comment_t c = rfx_comment(request, RFX_TEO, len);
    c.id = id;
    return rfx_ev(REQUESTS_COMMENTED, &c, sizeof c);
}

static void fold_one(const ev_t *e) {
    rfx_fold(&g_st, e);
}

static void start_with_one_request(void) {
    ev_t e = opened(1, RFX_MIRA, 5, 4);
    rfx_reset(&g_st);
    fold_one(&e);
}

static bool unchanged_by(const ev_t *e) {
    memcpy(&g_before, &g_st, sizeof g_st);
    fold_one(e);
    return memcmp(&g_before, &g_st, sizeof g_st) == 0;
}

static void t_opened_creates_a_new_entry_and_an_empty_body(ctest_t *t) {
    const requests_entry_t *x;
    start_with_one_request();
    x = &g_st.list.req[0];
    CHECK_EQ_U64(t, g_st.list.n_requests, 1);
    CHECK_EQ_I64(t, x->created_utc, RFX_NOW);
    CHECK_EQ_I64(t, x->changed_utc, RFX_NOW);
    CHECK_EQ_I64(t, x->edited_utc, 0);
    CHECK_EQ_U64(t, x->author, RFX_MIRA);
    CHECK_EQ_U64(t, x->changed_by, RFX_MIRA);
    CHECK_EQ_U64(t, x->kind, REQUESTS_BUG);
    CHECK_EQ_U64(t, x->status, REQUESTS_STATUS_NEW);
    CHECK_EQ_U64(t, x->prev_status, 0);
    CHECK_EQ_U64(t, x->title_len, 5);
    CHECK_EQ_U64(t, g_st.bodies.body[0].len, 4);
    CHECK_EQ_U64(t, g_st.history.n_changes, 0);
}

static void t_opened_out_of_sequence_is_ignored(ctest_t *t) {
    ev_t again = opened(1, RFX_TEO, 9, 9), skipped = opened(3, RFX_TEO, 9, 9);
    start_with_one_request();
    CHECK(t, unchanged_by(&again));
    memcpy(&g_before, &g_st, sizeof g_st);
    requests_fold_list(&g_st.list, &skipped);
    CHECK_EQ_MEM(t, &g_st.list, sizeof g_st.list, &g_before.list, sizeof g_before.list);
}

static void t_opened_on_a_full_list_is_ignored(ctest_t *t) {
    ev_t next = opened(REQUESTS_CAP + 1u, RFX_TEO, 9, 9);
    rfx_reset(&g_st);
    g_st.list.n_requests = REQUESTS_CAP;
    CHECK(t, unchanged_by(&next));
}

static void t_title_part_fills_the_title_of_a_known_request(ctest_t *t) {
    ev_t part = part_fact(REQUESTS_TITLE_PART, REQUESTS_FIELD_TITLE, 1, "Lamps", 0);
    ev_t stranger = part_fact(REQUESTS_TITLE_PART, REQUESTS_FIELD_TITLE, 2, "Lamps", 0);
    start_with_one_request();
    CHECK(t, unchanged_by(&stranger));
    fold_one(&part);
    CHECK(t, requests_title_complete(&g_st.list, 1));
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 1), "Lamps"));
}

static void t_title_part_with_another_field_is_ignored(ctest_t *t) {
    ev_t part = part_fact(REQUESTS_TITLE_PART, REQUESTS_FIELD_BODY, 1, "Lamps", 0);
    start_with_one_request();
    CHECK(t, unchanged_by(&part));
}

static void t_body_part_fills_the_body(ctest_t *t) {
    ev_t part = part_fact(REQUESTS_BODY_PART, REQUESTS_FIELD_BODY, 1, "Dim.", 0);
    ev_t wrong = part_fact(REQUESTS_BODY_PART, REQUESTS_FIELD_COMMENT, 1, "Dim.", 0);
    start_with_one_request();
    CHECK(t, unchanged_by(&wrong));
    fold_one(&part);
    CHECK(t, requests_body_complete(&g_st.bodies, 1));
    CHECK(t, rfx_str_is(requests_body(&g_st.bodies, 1), "Dim."));
}

static void t_edited_marks_the_entry_and_resets_only_edited_texts(ctest_t *t) {
    ev_t title = part_fact(REQUESTS_TITLE_PART, REQUESTS_FIELD_TITLE, 1, "Lamps", 0);
    ev_t body = part_fact(REQUESTS_BODY_PART, REQUESTS_FIELD_BODY, 1, "Dim.", 0);
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_BODY, 0, 7);
    ev_t e = rfx_ev(REQUESTS_EDITED, &d, sizeof d);
    start_with_one_request();
    fold_one(&title);
    fold_one(&body);
    fold_one(&e);
    CHECK_EQ_I64(t, g_st.list.req[0].edited_utc, d.at);
    CHECK(t, requests_title_complete(&g_st.list, 1));
    CHECK_EQ_U64(t, g_st.bodies.body[0].len, 7);
    CHECK(t, !requests_body_complete(&g_st.bodies, 1));
    d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_TITLE, 3, 0);
    e = rfx_ev(REQUESTS_EDITED, &d, sizeof d);
    fold_one(&e);
    CHECK_EQ_U64(t, g_st.list.req[0].title_len, 3);
    CHECK(t, !requests_title_complete(&g_st.list, 1));
    CHECK_EQ_U64(t, g_st.bodies.body[0].len, 7);
}

static void t_edited_appends_an_edit_entry_to_the_history(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_TITLE | REQUESTS_EDITS_BODY, 3, 2);
    ev_t e = rfx_ev(REQUESTS_EDITED, &d, sizeof d);
    const requests_change_t *c = &g_st.history.change[0];
    start_with_one_request();
    fold_one(&e);
    CHECK_EQ_U64(t, g_st.history.n_changes, 1);
    CHECK_EQ_I64(t, c->at, d.at);
    CHECK_EQ_U64(t, c->request, 1);
    CHECK_EQ_U64(t, c->by, RFX_MIRA);
    CHECK_EQ_U64(t, c->edits, 3);
    CHECK_EQ_U64(t, c->status, 0);
    CHECK_EQ_U64(t, c->note_len, 0);
}

static ev_t status_fact(uint8_t status, uint8_t from, uint32_t duplicate_of, const char *note) {
    requests_status_t x = rfx_status(1, RFX_TEO, status, duplicate_of);
    x.from = from;
    x.note_len = (uint8_t)strlen(note);
    memcpy(x.note, note, x.note_len);
    return rfx_ev(REQUESTS_STATUS_SET, &x, sizeof x);
}

static void t_status_set_moves_the_entry(ctest_t *t) {
    ev_t e = status_fact(REQUESTS_STATUS_DUPLICATE, REQUESTS_STATUS_NEW, 7, "");
    const requests_entry_t *x = &g_st.list.req[0];
    start_with_one_request();
    fold_one(&e);
    CHECK_EQ_U64(t, x->status, REQUESTS_STATUS_DUPLICATE);
    CHECK_EQ_U64(t, x->prev_status, REQUESTS_STATUS_NEW);
    CHECK_EQ_I64(t, x->changed_utc, RFX_NOW + 120);
    CHECK_EQ_U64(t, x->changed_by, RFX_TEO);
    CHECK_EQ_U64(t, x->duplicate_of, 7);
    CHECK_EQ_I64(t, x->created_utc, RFX_NOW);
}

static void t_status_set_appends_a_status_entry_with_its_note(ctest_t *t) {
    ev_t e = status_fact(REQUESTS_STATUS_PLANNED, REQUESTS_STATUS_NEW, 0, "next spring");
    const requests_change_t *c = &g_st.history.change[0];
    start_with_one_request();
    fold_one(&e);
    CHECK_EQ_U64(t, g_st.history.n_changes, 1);
    CHECK_EQ_U64(t, c->status, REQUESTS_STATUS_PLANNED);
    CHECK_EQ_U64(t, c->from, REQUESTS_STATUS_NEW);
    CHECK_EQ_U64(t, c->by, RFX_TEO);
    CHECK_EQ_U64(t, c->edits, 0);
    CHECK_EQ_U64(t, c->note_len, 11);
    CHECK_EQ_MEM(t, c->note, 11, "next spring", 11);
    CHECK_EQ_U64(t, (uint8_t)c->note[11], 0);
}

static void t_commented_counts_on_the_request_and_adds_the_comment(ctest_t *t) {
    ev_t first = commented(1, 1, 6), second = commented(2, 1, 2);
    const requests_comment_entry_t *c = &g_st.comments.comment[0];
    start_with_one_request();
    fold_one(&first);
    fold_one(&second);
    CHECK_EQ_U64(t, g_st.list.req[0].n_comments, 2);
    CHECK_EQ_I64(t, g_st.list.req[0].commented_utc, RFX_NOW + 180);
    CHECK_EQ_U64(t, g_st.comments.n_comments, 2);
    CHECK_EQ_I64(t, c->at, RFX_NOW + 180);
    CHECK_EQ_U64(t, c->request, 1);
    CHECK_EQ_U64(t, c->author, RFX_TEO);
    CHECK_EQ_U64(t, c->len, 6);
}

static void t_commented_twice_or_out_of_sequence_is_ignored(ctest_t *t) {
    ev_t first = commented(1, 1, 6), skipped = commented(3, 1, 6), stranger = commented(2, 9, 6);
    start_with_one_request();
    fold_one(&first);
    CHECK(t, unchanged_by(&first));
    CHECK(t, unchanged_by(&skipped));
    memcpy(&g_before, &g_st, sizeof g_st);
    requests_fold_list(&g_st.list, &stranger);
    CHECK_EQ_MEM(t, &g_st.list, sizeof g_st.list, &g_before.list, sizeof g_before.list);
}

static void t_comment_part_fills_a_known_comment(ctest_t *t) {
    ev_t first = commented(1, 1, 6), part = part_fact(REQUESTS_COMMENT_PART, REQUESTS_FIELD_COMMENT, 1, "Agreed", 0);
    ev_t stranger = part_fact(REQUESTS_COMMENT_PART, REQUESTS_FIELD_COMMENT, 2, "Agreed", 0);
    start_with_one_request();
    fold_one(&first);
    CHECK(t, unchanged_by(&stranger));
    fold_one(&part);
    CHECK(t, requests_comment_complete(&g_st.comments.comment[0]));
    CHECK(t, rfx_str_is(requests_comment_text(&g_st.comments.comment[0]), "Agreed"));
}

static void t_rejected_is_counted_and_saturates(ctest_t *t) {
    requests_rejected_t r = {1, REQUESTS_EDIT, REQUESTS_REJECT_UNKNOWN, 0};
    ev_t e = rfx_ev(REQUESTS_REJECTED, &r, sizeof r);
    start_with_one_request();
    fold_one(&e);
    fold_one(&e);
    CHECK_EQ_U64(t, g_st.list.n_rejected, 2);
    g_st.list.n_rejected = UINT32_MAX;
    fold_one(&e);
    CHECK_EQ_U64(t, g_st.list.n_rejected, UINT32_MAX);
}

static void t_facts_on_an_unknown_request_change_nothing(ctest_t *t) {
    requests_edit_t d = rfx_edit(2, RFX_MIRA, REQUESTS_EDITS_TITLE, 3, 0);
    ev_t edit = rfx_ev(REQUESTS_EDITED, &d, sizeof d);
    requests_status_t x = rfx_status(2, RFX_TEO, REQUESTS_STATUS_DONE, 0);
    ev_t status = rfx_ev(REQUESTS_STATUS_SET, &x, sizeof x);
    start_with_one_request();
    memcpy(&g_before, &g_st, sizeof g_st);
    requests_fold_list(&g_st.list, &edit);
    requests_fold_list(&g_st.list, &status);
    CHECK_EQ_MEM(t, &g_st.list, sizeof g_st.list, &g_before.list, sizeof g_before.list);
}

static void t_other_types_wrong_versions_and_null_change_nothing(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_FEATURE, 4, 0);
    ev_t command = rfx_ev(REQUESTS_OPEN, &o, sizeof o), old = opened(2, RFX_TEO, 4, 0), other = command;
    old.h.ver = 2;
    other.h.type = 0x0100;
    start_with_one_request();
    CHECK(t, unchanged_by(&command));
    CHECK(t, unchanged_by(&old));
    CHECK(t, unchanged_by(&other));
    requests_fold_list(NULL, &old);
    requests_fold_bodies(&g_st.bodies, NULL);
    requests_fold_comments(NULL, NULL);
    requests_fold_history(&g_st.history, NULL);
    CHECK_EQ_MEM(t, &g_st, sizeof g_st, &g_before, sizeof g_before);
}

static void t_a_fold_ignores_facts_it_does_not_consume(ctest_t *t) {
    ev_t body = part_fact(REQUESTS_BODY_PART, REQUESTS_FIELD_BODY, 1, "Dim.", 0);
    ev_t title = part_fact(REQUESTS_TITLE_PART, REQUESTS_FIELD_TITLE, 1, "Lamps", 0);
    start_with_one_request();
    memcpy(&g_before, &g_st, sizeof g_st);
    requests_fold_list(&g_st.list, &body);
    requests_fold_comments(&g_st.comments, &title);
    requests_fold_history(&g_st.history, &title);
    requests_fold_bodies(&g_st.bodies, &title);
    CHECK_EQ_MEM(t, &g_st, sizeof g_st, &g_before, sizeof g_before);
}

CTEST_SUITE("requests_fold",
    {"opened_creates_a_new_entry_and_an_empty_body", t_opened_creates_a_new_entry_and_an_empty_body},
    {"opened_out_of_sequence_is_ignored", t_opened_out_of_sequence_is_ignored},
    {"opened_on_a_full_list_is_ignored", t_opened_on_a_full_list_is_ignored},
    {"title_part_fills_the_title_of_a_known_request", t_title_part_fills_the_title_of_a_known_request},
    {"title_part_with_another_field_is_ignored", t_title_part_with_another_field_is_ignored},
    {"body_part_fills_the_body", t_body_part_fills_the_body},
    {"edited_marks_the_entry_and_resets_only_edited_texts", t_edited_marks_the_entry_and_resets_only_edited_texts},
    {"edited_appends_an_edit_entry_to_the_history", t_edited_appends_an_edit_entry_to_the_history},
    {"status_set_moves_the_entry", t_status_set_moves_the_entry},
    {"status_set_appends_a_status_entry_with_its_note", t_status_set_appends_a_status_entry_with_its_note},
    {"commented_counts_on_the_request_and_adds_the_comment",
     t_commented_counts_on_the_request_and_adds_the_comment},
    {"commented_twice_or_out_of_sequence_is_ignored", t_commented_twice_or_out_of_sequence_is_ignored},
    {"comment_part_fills_a_known_comment", t_comment_part_fills_a_known_comment},
    {"rejected_is_counted_and_saturates", t_rejected_is_counted_and_saturates},
    {"facts_on_an_unknown_request_change_nothing", t_facts_on_an_unknown_request_change_nothing},
    {"other_types_wrong_versions_and_null_change_nothing", t_other_types_wrong_versions_and_null_change_nothing},
    {"a_fold_ignores_facts_it_does_not_consume", t_a_fold_ignores_facts_it_does_not_consume})
