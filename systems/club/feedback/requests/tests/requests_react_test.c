#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

enum { CORR = 41, MONO_MS = 9000, OUT_CAP = 8 };

static rfx_store_t g_st;
static ev_t g_out[OUT_CAP];
static unsigned g_n;

static void start(void) {
    rfx_reset(&g_st);
    (void)rfx_create(&g_st, RFX_MIRA, REQUESTS_FEATURE, "Lamps", "Dim.");
}

static const ev_t *react_once(uint16_t type, const void *payload, size_t n) {
    ev_t cmd = rfx_ev(type, payload, n);
    cmd.h.corr = CORR;
    cmd.h.mono_ms = MONO_MS;
    memset(g_out, 0, sizeof g_out);
    g_n = rfx_react(&g_st, &cmd, g_out, OUT_CAP);
    return g_out;
}

static bool refused(uint16_t type, const void *payload, size_t n, uint8_t reason, uint32_t subject) {
    requests_rejected_t r;
    (void)react_once(type, payload, n);
    r = rfx_rejected(&g_out[0]);
    return g_n == 1 && g_out[0].h.type == REQUESTS_REJECTED && r.reason == reason && r.subject == subject &&
           r.command == type && r.field == 0 && g_out[0].h.corr == CORR && g_out[0].h.mono_ms == MONO_MS;
}

static bool open_refused(const requests_open_t *o, uint8_t reason) {
    return refused(REQUESTS_OPEN, o, sizeof *o, reason, 0);
}

static void t_open_emits_opened_with_the_next_id(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_BUG, REQUESTS_TITLE_MAX, REQUESTS_BODY_MAX), got;
    start();
    (void)react_once(REQUESTS_OPEN, &o, sizeof o);
    CHECK_EQ_U64(t, g_n, 1);
    CHECK_EQ_U64(t, g_out[0].h.type, REQUESTS_OPENED);
    CHECK_EQ_U64(t, g_out[0].h.corr, CORR);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, MONO_MS);
    CHECK(t, ev_get(&g_out[0], requests_row(REQUESTS_OPENED), &got, sizeof got));
    o.id = 2;
    CHECK_EQ_MEM(t, &got, sizeof got, &o, sizeof o);
}

static void t_open_malformed(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_BUG, 4, 0);
    start();
    o.id = 1;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_MALFORMED));
    o.id = 0;
    o.reserved[2] = 1;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_MALFORMED));
    o.reserved[2] = 0;
    o.at = 0;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_MALFORMED));
    o.at = -5;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_MALFORMED));
}

static void t_open_nobody(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_NOBODY, REQUESTS_BUG, 4, 0);
    start();
    CHECK(t, open_refused(&o, REQUESTS_REJECT_NOBODY));
}

static void t_open_bad_kind(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, 0, 4, 0);
    start();
    CHECK(t, open_refused(&o, REQUESTS_REJECT_BAD_KIND));
    o.kind = 3;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_BAD_KIND));
}

static void t_open_bad_length(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_FEATURE, 0, 0);
    start();
    CHECK(t, open_refused(&o, REQUESTS_REJECT_BAD_LENGTH));
    o.title_len = REQUESTS_TITLE_MAX + 1;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_BAD_LENGTH));
    o.title_len = 1;
    o.body_len = REQUESTS_BODY_MAX + 1;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_BAD_LENGTH));
    o.body_len = REQUESTS_BODY_MAX;
    CHECK_EQ_U64(t, react_once(REQUESTS_OPEN, &o, sizeof o)[0].h.type, REQUESTS_OPENED);
}

static void t_open_full(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_FEATURE, 4, 0);
    start();
    g_st.list.n_requests = REQUESTS_CAP;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_FULL));
}

static void t_open_checks_run_in_the_listed_order(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_NOBODY, 9, 0, 0);
    start();
    g_st.list.n_requests = REQUESTS_CAP;
    o.at = 0;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_MALFORMED));
    o.at = RFX_NOW;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_NOBODY));
    o.author = RFX_TEO;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_BAD_KIND));
    o.kind = REQUESTS_BUG;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_BAD_LENGTH));
    o.title_len = 4;
    CHECK(t, open_refused(&o, REQUESTS_REJECT_FULL));
}

static bool edit_refused(const requests_edit_t *d, uint8_t reason) {
    return refused(REQUESTS_EDIT, d, sizeof *d, reason, d->request);
}

static void t_edit_emits_edited_as_a_copy(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_TITLE | REQUESTS_EDITS_BODY, REQUESTS_TITLE_MAX,
                                 REQUESTS_BODY_MAX);
    start();
    (void)react_once(REQUESTS_EDIT, &d, sizeof d);
    CHECK_EQ_U64(t, g_n, 1);
    CHECK_EQ_U64(t, g_out[0].h.type, REQUESTS_EDITED);
    CHECK_EQ_U64(t, g_out[0].h.corr, CORR);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, MONO_MS);
    CHECK_EQ_MEM(t, g_out[0].p.b, sizeof d, &d, sizeof d);
}

static void t_edit_malformed(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_BODY, 0, 3);
    start();
    d.at = 0;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_MALFORMED));
    d.at = RFX_NOW;
    d.reserved[0] = 1;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_MALFORMED));
    d.reserved[0] = 0;
    d.edits = 0;
    d.body_len = 0;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_MALFORMED));
    d.edits = REQUESTS_EDITS_BODY | 4;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_MALFORMED));
    d.edits = REQUESTS_EDITS_BODY;
    d.title_len = 3;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_MALFORMED));
    d.edits = REQUESTS_EDITS_TITLE;
    d.body_len = 3;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_MALFORMED));
}

static void t_edit_nobody(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_NOBODY, REQUESTS_EDITS_BODY, 0, 3);
    start();
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_NOBODY));
}

static void t_edit_unknown(ctest_t *t) {
    requests_edit_t d = rfx_edit(2, RFX_MIRA, REQUESTS_EDITS_BODY, 0, 3);
    start();
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_UNKNOWN));
    d.request = 0;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_UNKNOWN));
}

static void t_edit_not_author(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_TEO, REQUESTS_EDITS_BODY, 0, 3);
    start();
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_NOT_AUTHOR));
}

static void t_edit_closed(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_BODY, 0, 3);
    start();
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_DECLINED, 0), RFX_NOT_REJECTED);
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_CLOSED));
}

static void t_edit_bad_length(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_TITLE, 0, 0);
    start();
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_BAD_LENGTH));
    d.title_len = REQUESTS_TITLE_MAX + 1;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_BAD_LENGTH));
    d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_BODY, 0, REQUESTS_BODY_MAX + 1);
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_BAD_LENGTH));
    d.body_len = 0;
    CHECK_EQ_U64(t, react_once(REQUESTS_EDIT, &d, sizeof d)[0].h.type, REQUESTS_EDITED);
}

static void t_edit_changes_full(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_BODY, 0, 3);
    start();
    g_st.history.n_changes = REQUESTS_CHANGES_CAP;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_CHANGES_FULL));
}

static void t_edit_checks_run_in_the_listed_order(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_NOBODY, REQUESTS_EDITS_TITLE, 0, 0);
    start();
    g_st.history.n_changes = REQUESTS_CHANGES_CAP;
    d.at = 0;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_MALFORMED));
    d.at = RFX_NOW;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_NOBODY));
    d.by = RFX_TEO;
    d.request = 2;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_UNKNOWN));
    d.request = 1;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_NOT_AUTHOR));
    d.by = RFX_MIRA;
    g_st.list.req[0].status = REQUESTS_STATUS_DONE;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_CLOSED));
    g_st.list.req[0].status = REQUESTS_STATUS_PLANNED;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_BAD_LENGTH));
    d.title_len = 2;
    CHECK(t, edit_refused(&d, REQUESTS_REJECT_CHANGES_FULL));
}

static bool comment_refused(const requests_comment_t *c, uint8_t reason) {
    return refused(REQUESTS_COMMENT, c, sizeof *c, reason, c->request);
}

static void t_comment_emits_commented_with_the_next_id(ctest_t *t) {
    requests_comment_t c = rfx_comment(1, RFX_TEO, REQUESTS_COMMENT_MAX), got;
    start();
    CHECK_EQ_U64(t, rfx_add_comment(&g_st, 1, RFX_MIRA, "First."), 1);
    (void)react_once(REQUESTS_COMMENT, &c, sizeof c);
    CHECK_EQ_U64(t, g_n, 1);
    CHECK_EQ_U64(t, g_out[0].h.type, REQUESTS_COMMENTED);
    CHECK_EQ_U64(t, g_out[0].h.corr, CORR);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, MONO_MS);
    CHECK(t, ev_get(&g_out[0], requests_row(REQUESTS_COMMENTED), &got, sizeof got));
    c.id = 2;
    CHECK_EQ_MEM(t, &got, sizeof got, &c, sizeof c);
}

static void t_comment_malformed(ctest_t *t) {
    requests_comment_t c = rfx_comment(1, RFX_TEO, 4);
    start();
    c.id = 1;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_MALFORMED));
    c.id = 0;
    c.reserved = 1;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_MALFORMED));
    c.reserved = 0;
    c.at = 0;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_MALFORMED));
}

static void t_comment_nobody(ctest_t *t) {
    requests_comment_t c = rfx_comment(1, RFX_NOBODY, 4);
    start();
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_NOBODY));
}

static void t_comment_unknown(ctest_t *t) {
    requests_comment_t c = rfx_comment(2, RFX_TEO, 4);
    start();
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_UNKNOWN));
}

static void t_comment_bad_length(ctest_t *t) {
    requests_comment_t c = rfx_comment(1, RFX_TEO, 0);
    start();
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_BAD_LENGTH));
    c.len = REQUESTS_COMMENT_MAX + 1;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_BAD_LENGTH));
}

static void t_comment_comments_full(ctest_t *t) {
    requests_comment_t c = rfx_comment(1, RFX_TEO, 4);
    start();
    g_st.comments.n_comments = REQUESTS_COMMENTS_CAP;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_COMMENTS_FULL));
}

static void t_comment_checks_run_in_the_listed_order(ctest_t *t) {
    requests_comment_t c = rfx_comment(2, RFX_NOBODY, 0);
    start();
    g_st.comments.n_comments = REQUESTS_COMMENTS_CAP;
    c.reserved = 7;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_MALFORMED));
    c.reserved = 0;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_NOBODY));
    c.author = RFX_TEO;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_UNKNOWN));
    c.request = 1;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_BAD_LENGTH));
    c.len = 1;
    CHECK(t, comment_refused(&c, REQUESTS_REJECT_COMMENTS_FULL));
}

static void t_facts_other_types_and_wrong_versions_yield_nothing(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_FEATURE, 4, 0);
    ev_t cmd = rfx_ev(REQUESTS_OPEN, &o, sizeof o);
    start();
    CHECK_EQ_U64(t, react_once(REQUESTS_OPENED, &o, sizeof o)[0].h.type, 0);
    CHECK_EQ_U64(t, g_n, 0);
    cmd.h.ver = 2;
    CHECK_EQ_U64(t, rfx_react(&g_st, &cmd, g_out, OUT_CAP), 0);
    cmd.h.ver = 1;
    cmd.h.type = 0x0100;
    CHECK_EQ_U64(t, rfx_react(&g_st, &cmd, g_out, OUT_CAP), 0);
}

static void t_null_arguments_yield_nothing(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_FEATURE, 4, 0);
    ev_t cmd = rfx_ev(REQUESTS_OPEN, &o, sizeof o);
    const void *slices[4] = {&g_st.list, &g_st.bodies, NULL, &g_st.history};
    rx_emit_t emit = {g_out, 0, OUT_CAP};
    start();
    requests_react(slices, &cmd, &emit);
    CHECK_EQ_U64(t, emit.n, 0);
    slices[2] = &g_st.comments;
    requests_react(NULL, &cmd, &emit);
    requests_react(slices, NULL, &emit);
    requests_react(slices, &cmd, NULL);
    CHECK_EQ_U64(t, emit.n, 0);
    requests_react(slices, &cmd, &emit);
    CHECK_EQ_U64(t, emit.n, 1);
}

static void t_no_room_to_emit_marks_overflow(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_FEATURE, 4, 0);
    ev_t cmd = rfx_ev(REQUESTS_OPEN, &o, sizeof o);
    start();
    CHECK_EQ_U64(t, rfx_react(&g_st, &cmd, g_out, 0), 1);
}

CTEST_SUITE("requests_react",
    {"open_emits_opened_with_the_next_id", t_open_emits_opened_with_the_next_id},
    {"open_malformed", t_open_malformed},
    {"open_nobody", t_open_nobody},
    {"open_bad_kind", t_open_bad_kind},
    {"open_bad_length", t_open_bad_length},
    {"open_full", t_open_full},
    {"open_checks_run_in_the_listed_order", t_open_checks_run_in_the_listed_order},
    {"edit_emits_edited_as_a_copy", t_edit_emits_edited_as_a_copy},
    {"edit_malformed", t_edit_malformed},
    {"edit_nobody", t_edit_nobody},
    {"edit_unknown", t_edit_unknown},
    {"edit_not_author", t_edit_not_author},
    {"edit_closed", t_edit_closed},
    {"edit_bad_length", t_edit_bad_length},
    {"edit_changes_full", t_edit_changes_full},
    {"edit_checks_run_in_the_listed_order", t_edit_checks_run_in_the_listed_order},
    {"comment_emits_commented_with_the_next_id", t_comment_emits_commented_with_the_next_id},
    {"comment_malformed", t_comment_malformed},
    {"comment_nobody", t_comment_nobody},
    {"comment_unknown", t_comment_unknown},
    {"comment_bad_length", t_comment_bad_length},
    {"comment_comments_full", t_comment_comments_full},
    {"comment_checks_run_in_the_listed_order", t_comment_checks_run_in_the_listed_order},
    {"facts_other_types_and_wrong_versions_yield_nothing", t_facts_other_types_and_wrong_versions_yield_nothing},
    {"null_arguments_yield_nothing", t_null_arguments_yield_nothing},
    {"no_room_to_emit_marks_overflow", t_no_room_to_emit_marks_overflow})
