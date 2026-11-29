#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

enum { BODY_LEN = 120, OUT_CAP = 8 };

static rfx_store_t g_st;
static ev_t g_out[OUT_CAP];
static char g_body[BODY_LEN + 1];

static const char *body_text(void) {
    size_t i;
    for (i = 0; i < BODY_LEN; i++) g_body[i] = (char)('a' + i % 26u);
    g_body[BODY_LEN] = '\0';
    return g_body;
}

static uint32_t open_bare(uint16_t title_len, uint16_t body_len) {
    requests_open_t o = rfx_open(RFX_MIRA, REQUESTS_FEATURE, title_len, body_len);
    (void)rfx_send(&g_st, REQUESTS_OPEN, &o, sizeof o);
    return g_st.list.n_requests;
}

static void start(uint16_t title_len, uint16_t body_len) {
    rfx_reset(&g_st);
    (void)open_bare(title_len, body_len);
}

static uint8_t put(uint8_t field, uint32_t owner, const char *text, size_t part) {
    textparts_part_t p = rfx_part(field, owner, text, part);
    return rfx_send(&g_st, REQUESTS_PUT_TEXT, &p, sizeof p);
}

static bool refused_part(const textparts_part_t *p, uint8_t reason, uint32_t subject) {
    ev_t cmd = rfx_ev(REQUESTS_PUT_TEXT, p, sizeof *p);
    requests_rejected_t r;
    unsigned n = rfx_react(&g_st, &cmd, g_out, OUT_CAP);
    r = rfx_rejected(&g_out[0]);
    return n == 1 && g_out[0].h.type == REQUESTS_REJECTED && r.reason == reason && r.subject == subject &&
           r.command == REQUESTS_PUT_TEXT && r.field == p->field;
}

static void t_parts_in_order_complete_the_text(ctest_t *t) {
    const char *body = body_text();
    textparts_part_t p = rfx_part(REQUESTS_FIELD_BODY, 1, body, 0), got;
    ev_t cmd = rfx_ev(REQUESTS_PUT_TEXT, &p, sizeof p);
    start(5, BODY_LEN);
    CHECK_EQ_U64(t, rfx_react(&g_st, &cmd, g_out, OUT_CAP), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, REQUESTS_BODY_PART);
    CHECK(t, ev_get(&g_out[0], requests_row(REQUESTS_BODY_PART), &got, sizeof got));
    CHECK_EQ_MEM(t, &got, sizeof got, &p, sizeof p);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 0), RFX_NOT_REJECTED);
    CHECK(t, !requests_body_complete(&g_st.bodies, 1));
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 1), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 2), RFX_NOT_REJECTED);
    CHECK(t, requests_body_complete(&g_st.bodies, 1));
    CHECK(t, rfx_str_is(requests_body(&g_st.bodies, 1), body));
}

static void t_part_zero_restarts_the_text(ctest_t *t) {
    const char *body = body_text();
    start(5, BODY_LEN);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 1), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, g_st.bodies.body[0].state.len, TEXTPARTS_PART_BYTES);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 1), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 2), RFX_NOT_REJECTED);
    CHECK(t, rfx_str_is(requests_body(&g_st.bodies, 1), body));
}

static void t_skipped_part_is_not_expected(ctest_t *t) {
    const char *body = body_text();
    start(5, BODY_LEN);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 1), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 2), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 0), RFX_NOT_REJECTED);
}

static void t_wrong_n_parts_is_not_expected(ctest_t *t) {
    const char *body = body_text();
    start(5, BODY_LEN);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, rfx_fill(100, 'q'), 1), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, body, 1), RFX_NOT_REJECTED);
}

static void t_part_over_the_declared_length_is_not_expected(ctest_t *t) {
    const char *longer = rfx_fill(BODY_LEN + 40, 'w');
    start(5, BODY_LEN);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, longer, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, longer, 1), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, longer, 2), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    start(10, 0);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, rfx_fill(60, 't'), 0), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
}

static void t_short_last_part_is_not_expected(ctest_t *t) {
    const char *shorter = rfx_fill(BODY_LEN - 10, 's');
    start(10, BODY_LEN);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, shorter, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, shorter, 1), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, shorter, 2), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, "abc", 0), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    CHECK(t, !requests_title_complete(&g_st.list, 1));
}

static void t_part_after_completion_is_not_expected(ctest_t *t) {
    start(5, 0);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, "Lamps", 0), RFX_NOT_REJECTED);
    CHECK(t, requests_title_complete(&g_st.list, 1));
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, "Lamps", 0), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, "Doors", 0), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 1), "Lamps"));
}

static void t_part_for_a_declared_length_zero_is_not_expected(ctest_t *t) {
    start(5, 0);
    CHECK(t, requests_body_complete(&g_st.bodies, 1));
    CHECK_EQ_U64(t, requests_body(&g_st.bodies, 1).len, 0);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, "Dim.", 0), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
    CHECK(t, requests_body_complete(&g_st.bodies, 1));
}

static void t_part_for_a_comment_completes_the_comment(ctest_t *t) {
    requests_comment_t c = rfx_comment(1, RFX_TEO, 6);
    const requests_comment_entry_t *x = &g_st.comments.comment[0];
    start(5, 0);
    CHECK_EQ_U64(t, rfx_send(&g_st, REQUESTS_COMMENT, &c, sizeof c), RFX_NOT_REJECTED);
    CHECK(t, !requests_comment_complete(x));
    CHECK_EQ_U64(t, requests_comment_text(x).len, 0);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_COMMENT, 1, "Agreed", 0), RFX_NOT_REJECTED);
    CHECK(t, requests_comment_complete(x));
    CHECK(t, rfx_str_is(requests_comment_text(x), "Agreed"));
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_COMMENT, 1, "Agreed", 0), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
}

static void t_title_is_incomplete_until_its_last_part(ctest_t *t) {
    const char *title = rfx_fill(REQUESTS_TITLE_MAX, 'T');
    start(REQUESTS_TITLE_MAX, 0);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, title, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, title, 1), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, title, 2), RFX_NOT_REJECTED);
    CHECK(t, !requests_title_complete(&g_st.list, 1));
    CHECK_EQ_U64(t, requests_title(&g_st.list, 1).len, 0);
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, title, 3), RFX_NOT_REJECTED);
    CHECK(t, requests_title_complete(&g_st.list, 1));
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 1), title));
}

static void t_an_edit_resets_only_the_edited_field(ctest_t *t) {
    rfx_reset(&g_st);
    CHECK_EQ_U64(t, rfx_create(&g_st, RFX_MIRA, REQUESTS_BUG, "Lamps", "Dim."), 1);
    CHECK_EQ_U64(t, rfx_change(&g_st, 1, RFX_MIRA, NULL, ""), RFX_NOT_REJECTED);
    CHECK(t, requests_body_complete(&g_st.bodies, 1));
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 1), "Lamps"));
    CHECK_EQ_U64(t, rfx_change(&g_st, 1, RFX_MIRA, "Lights", NULL), RFX_NOT_REJECTED);
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 1), "Lights"));
    CHECK_EQ_U64(t, rfx_change(&g_st, 1, RFX_MIRA, NULL, "Too dim."), RFX_NOT_REJECTED);
    CHECK(t, rfx_str_is(requests_body(&g_st.bodies, 1), "Too dim."));
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 1), "Lights"));
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_TITLE, 1, "Lamps", 0), REQUESTS_REJECT_TEXT_NOT_EXPECTED);
}

static bool make_foreign_owner(uint8_t owner[CLUB_ID_BYTES]) {
    size_t i;
    uint32_t n;
    for (i = 0; i < CLUB_ID_BYTES; i++) {
        club_id_from_u32(owner, 1);
        owner[i] ^= 0xFF;
        if (!club_id_to_u32(owner, &n)) return true;
    }
    return false;
}

static void t_put_text_malformed(ctest_t *t) {
    textparts_part_t p = rfx_part(REQUESTS_FIELD_TITLE, 1, "Lamps", 0);
    start(5, 0);
    p.len = 0;
    CHECK(t, refused_part(&p, REQUESTS_REJECT_MALFORMED, 1));
    p = rfx_part(REQUESTS_FIELD_TITLE, 1, "Lamps", 0);
    p.text[0] = (char)0xC0;
    CHECK(t, refused_part(&p, REQUESTS_REJECT_MALFORMED, 1));
    p = rfx_part(REQUESTS_FIELD_TITLE, 1, "Lamps", 0);
    p.text[40] = 'x';
    CHECK(t, refused_part(&p, REQUESTS_REJECT_MALFORMED, 1));
    p = rfx_part(0, 1, "Lamps", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_MALFORMED, 1));
    p = rfx_part(4, 1, "Lamps", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_MALFORMED, 1));
    p = rfx_part(REQUESTS_FIELD_TITLE, 1, "Lamps", 0);
    CHECK(t, make_foreign_owner(p.owner));
    CHECK(t, refused_part(&p, REQUESTS_REJECT_MALFORMED, 0));
    p = rfx_part(REQUESTS_FIELD_BODY, 0, "Dim.", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_MALFORMED, 0));
}

static void t_put_text_unknown(ctest_t *t) {
    textparts_part_t p = rfx_part(REQUESTS_FIELD_TITLE, 2, "Lamps", 0);
    start(5, 4);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_UNKNOWN, 2));
    p = rfx_part(REQUESTS_FIELD_BODY, 9, "Dim.", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_UNKNOWN, 9));
    p = rfx_part(REQUESTS_FIELD_COMMENT, 1, "Agreed", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_UNKNOWN, 1));
}

static void t_put_text_bad_text(ctest_t *t) {
    textparts_part_t p = rfx_part(REQUESTS_FIELD_TITLE, 1, "La\tmp", 0);
    start(5, 5);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_BAD_TEXT, 1));
    p = rfx_part(REQUESTS_FIELD_TITLE, 1, "La\nmp", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_BAD_TEXT, 1));
    p = rfx_part(REQUESTS_FIELD_BODY, 1, "a\r\nb", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_BAD_TEXT, 1));
    p = rfx_part(REQUESTS_FIELD_BODY, 1, "ab\x7f", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_BAD_TEXT, 1));
    p = rfx_part(REQUESTS_FIELD_BODY, 1, "abcd", 0);
    p.text[1] = '\0';
    CHECK(t, refused_part(&p, REQUESTS_REJECT_BAD_TEXT, 1));
    CHECK_EQ_U64(t, put(REQUESTS_FIELD_BODY, 1, "a\tb\nc", 0), RFX_NOT_REJECTED);
    CHECK(t, rfx_str_is(requests_body(&g_st.bodies, 1), "a\tb\nc"));
}

static void t_put_text_text_not_expected(ctest_t *t) {
    textparts_part_t p = rfx_part(REQUESTS_FIELD_BODY, 1, "Dim.", 0);
    start(5, 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_TEXT_NOT_EXPECTED, 1));
}

static void t_put_text_checks_run_in_the_listed_order(ctest_t *t) {
    textparts_part_t p = rfx_part(REQUESTS_FIELD_COMMENT, 2, "a\x01", 0);
    start(5, 0);
    p.text[45] = 'x';
    CHECK(t, refused_part(&p, REQUESTS_REJECT_MALFORMED, 2));
    p.text[45] = '\0';
    CHECK(t, refused_part(&p, REQUESTS_REJECT_UNKNOWN, 2));
    p = rfx_part(REQUESTS_FIELD_BODY, 1, "a\x01", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_BAD_TEXT, 1));
    p = rfx_part(REQUESTS_FIELD_BODY, 1, "ab", 0);
    CHECK(t, refused_part(&p, REQUESTS_REJECT_TEXT_NOT_EXPECTED, 1));
}

CTEST_SUITE("requests_text",
    {"parts_in_order_complete_the_text", t_parts_in_order_complete_the_text},
    {"part_zero_restarts_the_text", t_part_zero_restarts_the_text},
    {"skipped_part_is_not_expected", t_skipped_part_is_not_expected},
    {"wrong_n_parts_is_not_expected", t_wrong_n_parts_is_not_expected},
    {"part_over_the_declared_length_is_not_expected", t_part_over_the_declared_length_is_not_expected},
    {"short_last_part_is_not_expected", t_short_last_part_is_not_expected},
    {"part_after_completion_is_not_expected", t_part_after_completion_is_not_expected},
    {"part_for_a_declared_length_zero_is_not_expected", t_part_for_a_declared_length_zero_is_not_expected},
    {"part_for_a_comment_completes_the_comment", t_part_for_a_comment_completes_the_comment},
    {"title_is_incomplete_until_its_last_part", t_title_is_incomplete_until_its_last_part},
    {"an_edit_resets_only_the_edited_field", t_an_edit_resets_only_the_edited_field},
    {"put_text_malformed", t_put_text_malformed},
    {"put_text_unknown", t_put_text_unknown},
    {"put_text_bad_text", t_put_text_bad_text},
    {"put_text_text_not_expected", t_put_text_text_not_expected},
    {"put_text_checks_run_in_the_listed_order", t_put_text_checks_run_in_the_listed_order})
