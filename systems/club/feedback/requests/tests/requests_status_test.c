#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

enum { CORR = 52, MONO_MS = 7000, OUT_CAP = 8 };

static rfx_store_t g_st;
static ev_t g_out[OUT_CAP];
static unsigned g_n;

static void start(void) {
    rfx_reset(&g_st);
    (void)rfx_create(&g_st, RFX_MIRA, REQUESTS_FEATURE, "Lamps", "Dim.");
    (void)rfx_create(&g_st, RFX_TEO, REQUESTS_BUG, "Door", "");
}

static void react_once(const requests_status_t *x) {
    ev_t cmd = rfx_ev(REQUESTS_SET_STATUS, x, sizeof *x);
    cmd.h.corr = CORR;
    cmd.h.mono_ms = MONO_MS;
    memset(g_out, 0, sizeof g_out);
    g_n = rfx_react(&g_st, &cmd, g_out, OUT_CAP);
}

static bool refused(const requests_status_t *x, uint8_t reason) {
    requests_rejected_t r;
    react_once(x);
    r = rfx_rejected(&g_out[0]);
    return g_n == 1 && g_out[0].h.type == REQUESTS_REJECTED && r.reason == reason && r.subject == x->request &&
           r.command == REQUESTS_SET_STATUS && r.field == 0 && g_out[0].h.corr == CORR;
}

static void put_note(requests_status_t *x, const char *note) {
    memset(x->note, 0, sizeof x->note);
    x->note_len = (uint8_t)strlen(note);
    memcpy(x->note, note, x->note_len);
}

static void t_set_status_emits_status_set_with_from(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_PLANNED, 0), got;
    start();
    put_note(&x, rfx_fill(REQUESTS_NOTE_MAX, 'n'));
    react_once(&x);
    CHECK_EQ_U64(t, g_n, 1);
    CHECK_EQ_U64(t, g_out[0].h.type, REQUESTS_STATUS_SET);
    CHECK_EQ_U64(t, g_out[0].h.corr, CORR);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, MONO_MS);
    CHECK(t, ev_get(&g_out[0], requests_row(REQUESTS_STATUS_SET), &got, sizeof got));
    x.from = REQUESTS_STATUS_NEW;
    CHECK_EQ_MEM(t, &got, sizeof got, &x, sizeof x);
}

static void t_set_status_duplicate_names_the_original(ctest_t *t) {
    requests_status_t x = rfx_status(2, RFX_MIRA, REQUESTS_STATUS_DUPLICATE, 1), got;
    start();
    react_once(&x);
    CHECK_EQ_U64(t, g_out[0].h.type, REQUESTS_STATUS_SET);
    CHECK(t, ev_get(&g_out[0], requests_row(REQUESTS_STATUS_SET), &got, sizeof got));
    CHECK_EQ_U64(t, got.duplicate_of, 1);
    CHECK_EQ_U64(t, got.from, REQUESTS_STATUS_NEW);
}

static void t_set_status_malformed(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_PLANNED, 0);
    start();
    x.at = 0;
    CHECK(t, refused(&x, REQUESTS_REJECT_MALFORMED));
    x.at = RFX_NOW;
    x.from = REQUESTS_STATUS_NEW;
    CHECK(t, refused(&x, REQUESTS_REJECT_MALFORMED));
    x.from = 0;
    x.reserved = 1;
    CHECK(t, refused(&x, REQUESTS_REJECT_MALFORMED));
    x.reserved = 0;
    x.note_len = REQUESTS_NOTE_MAX + 1;
    CHECK(t, refused(&x, REQUESTS_REJECT_MALFORMED));
    put_note(&x, "ok");
    x.note[2] = 'x';
    CHECK(t, refused(&x, REQUESTS_REJECT_MALFORMED));
    put_note(&x, "");
    x.duplicate_of = 2;
    CHECK(t, refused(&x, REQUESTS_REJECT_MALFORMED));
}

static void t_set_status_nobody(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_NOBODY, REQUESTS_STATUS_PLANNED, 0);
    start();
    CHECK(t, refused(&x, REQUESTS_REJECT_NOBODY));
}

static void t_set_status_unknown(ctest_t *t) {
    requests_status_t x = rfx_status(3, RFX_TEO, REQUESTS_STATUS_PLANNED, 0);
    start();
    CHECK(t, refused(&x, REQUESTS_REJECT_UNKNOWN));
    x.request = 0;
    CHECK(t, refused(&x, REQUESTS_REJECT_UNKNOWN));
}

static void t_set_status_bad_status(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, 0, 0);
    start();
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_STATUS));
    x.status = REQUESTS_STATUS_LAST + 1;
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_STATUS));
}

static void t_set_status_bad_text(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_PLANNED, 0);
    start();
    put_note(&x, "two\nlines");
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_TEXT));
    put_note(&x, "tab\there");
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_TEXT));
    put_note(&x, "bell\x7f");
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_TEXT));
    put_note(&x, "cut \xd0");
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_TEXT));
    put_note(&x, "overlong \xc0\xaf");
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_TEXT));
    put_note(&x, "zero");
    x.note[1] = '\0';
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_TEXT));
    put_note(&x, "\xd0\x9d\xd0\xb5 \xf0\x9f\x8e\x89");
    react_once(&x);
    CHECK_EQ_U64(t, g_out[0].h.type, REQUESTS_STATUS_SET);
}

static void t_set_status_same_status(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_NEW, 0);
    start();
    CHECK(t, refused(&x, REQUESTS_REJECT_SAME_STATUS));
    CHECK_EQ_U64(t, rfx_set(&g_st, 2, RFX_MIRA, REQUESTS_STATUS_DUPLICATE, 1), RFX_NOT_REJECTED);
    x = rfx_status(2, RFX_MIRA, REQUESTS_STATUS_DUPLICATE, 1);
    CHECK(t, refused(&x, REQUESTS_REJECT_SAME_STATUS));
}

static void t_set_status_withdrawn(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_ACCEPTED, 0);
    start();
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_MIRA, REQUESTS_STATUS_WITHDRAWN, 0), RFX_NOT_REJECTED);
    CHECK(t, refused(&x, REQUESTS_REJECT_WITHDRAWN));
}

static void t_set_status_not_author(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_WITHDRAWN, 0);
    start();
    CHECK(t, refused(&x, REQUESTS_REJECT_NOT_AUTHOR));
}

static void t_set_status_closed(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_MIRA, REQUESTS_STATUS_WITHDRAWN, 0);
    start();
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_DONE, 0), RFX_NOT_REJECTED);
    CHECK(t, refused(&x, REQUESTS_REJECT_CLOSED));
}

static void t_set_status_bad_duplicate(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_DUPLICATE, 0);
    start();
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_DUPLICATE));
    x.duplicate_of = 3;
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_DUPLICATE));
    x.duplicate_of = 1;
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_DUPLICATE));
    (void)rfx_create(&g_st, RFX_TEO, REQUESTS_BUG, "Bell", "");
    CHECK_EQ_U64(t, rfx_set(&g_st, 2, RFX_TEO, REQUESTS_STATUS_DUPLICATE, 3), RFX_NOT_REJECTED);
    x.duplicate_of = 2;
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_DUPLICATE));
}

static void t_set_status_changes_full(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_PLANNED, 0);
    start();
    g_st.history.n_changes = REQUESTS_CHANGES_CAP;
    CHECK(t, refused(&x, REQUESTS_REJECT_CHANGES_FULL));
}

static void t_set_status_checks_run_in_the_listed_order(ctest_t *t) {
    requests_status_t x = rfx_status(3, RFX_NOBODY, 0, 0);
    start();
    g_st.history.n_changes = REQUESTS_CHANGES_CAP;
    put_note(&x, "a\tb");
    x.reserved = 1;
    CHECK(t, refused(&x, REQUESTS_REJECT_MALFORMED));
    x.reserved = 0;
    CHECK(t, refused(&x, REQUESTS_REJECT_NOBODY));
    x.by = RFX_TEO;
    CHECK(t, refused(&x, REQUESTS_REJECT_UNKNOWN));
    x.request = 1;
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_STATUS));
    x.status = REQUESTS_STATUS_NEW;
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_TEXT));
    put_note(&x, "fine");
    CHECK(t, refused(&x, REQUESTS_REJECT_SAME_STATUS));
    x.status = REQUESTS_STATUS_WITHDRAWN;
    CHECK(t, refused(&x, REQUESTS_REJECT_NOT_AUTHOR));
    x.status = REQUESTS_STATUS_DUPLICATE;
    CHECK(t, refused(&x, REQUESTS_REJECT_BAD_DUPLICATE));
    x.duplicate_of = 2;
    CHECK(t, refused(&x, REQUESTS_REJECT_CHANGES_FULL));
}

static void t_only_the_author_reopens_a_withdrawn_request(ctest_t *t) {
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_WITHDRAWN, 0);
    start();
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_MIRA, REQUESTS_STATUS_WITHDRAWN, 0), RFX_NOT_REJECTED);
    x.status = REQUESTS_STATUS_DONE;
    CHECK(t, refused(&x, REQUESTS_REJECT_WITHDRAWN));
    x.by = RFX_MIRA;
    react_once(&x);
    CHECK_EQ_U64(t, g_out[0].h.type, REQUESTS_STATUS_SET);
}

CTEST_SUITE("requests_status",
    {"set_status_emits_status_set_with_from", t_set_status_emits_status_set_with_from},
    {"set_status_duplicate_names_the_original", t_set_status_duplicate_names_the_original},
    {"set_status_malformed", t_set_status_malformed},
    {"set_status_nobody", t_set_status_nobody},
    {"set_status_unknown", t_set_status_unknown},
    {"set_status_bad_status", t_set_status_bad_status},
    {"set_status_bad_text", t_set_status_bad_text},
    {"set_status_same_status", t_set_status_same_status},
    {"set_status_withdrawn", t_set_status_withdrawn},
    {"set_status_not_author", t_set_status_not_author},
    {"set_status_closed", t_set_status_closed},
    {"set_status_bad_duplicate", t_set_status_bad_duplicate},
    {"set_status_changes_full", t_set_status_changes_full},
    {"set_status_checks_run_in_the_listed_order", t_set_status_checks_run_in_the_listed_order},
    {"only_the_author_reopens_a_withdrawn_request", t_only_the_author_reopens_a_withdrawn_request})
