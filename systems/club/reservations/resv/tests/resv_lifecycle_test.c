#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

static rvfx_store_t g_st;

static void open_night(void) {
    rvfx_reset(&g_st);
    (void)rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END);
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    (void)rvfx_seed_row(&g_st, 2, 1, "booth-2");
}

static uint8_t refusal(uint16_t type, const void *payload, size_t n) {
    uint8_t reason;
    if (rvfx_send(&g_st, type, payload, n) == 0) return 0;
    reason = rvfx_reason(rvfx_fact(0));
    return reason == RVFX_NO_FACT ? 0 : reason;
}

static uint8_t reason_part(uint32_t change, uint8_t field, const char *text, size_t part) {
    uint8_t owner[16];
    textparts_part_t p;
    club_id_from_u32(owner, change);
    p = rvfx_part(owner, field, text, part);
    return refusal(RESV_REQUEST_TEXT, &p, sizeof p);
}

static uint32_t ask_cancel(unsigned resv) {
    resv_request_t r = rvfx_cancel(resv);
    return rvfx_ask(&g_st, &r);
}

static void t_request_text_refuses_malformed_and_unknown_owners(ctest_t *t) {
    uint8_t owner[16];
    textparts_part_t p;
    open_night();
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    club_id_from_u32(owner, 1);
    p = rvfx_part(owner, RESV_TEXT_REASON, "Guest called", 0);
    p.text[40] = 'x';
    CHECK_EQ_U64(t, refusal(RESV_REQUEST_TEXT, &p, sizeof p), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, reason_part(1, 0, "Guest called", 0), RESV_REJECT_BAD_TEXT);
    rvfx_id(owner, 1);
    p = rvfx_part(owner, RESV_TEXT_REASON, "Guest called", 0);
    CHECK_EQ_U64(t, refusal(RESV_REQUEST_TEXT, &p, sizeof p), RESV_REJECT_UNKNOWN);
    CHECK_EQ_U64(t, rvfx_rejected(rvfx_fact(0))->change, 0);
    CHECK_EQ_U64(t, reason_part(9, RESV_TEXT_REASON, "Guest called", 0), RESV_REJECT_UNKNOWN);
    CHECK_EQ_U64(t, rvfx_rejected(rvfx_fact(0))->change, 9);
}

static void t_request_text_refuses_texts_the_change_does_not_take(ctest_t *t) {
    const char *long_reason = rvfx_fill(RESV_CANCEL_REASON_MAX + 1, 'r');
    resv_rejected_t r;
    open_night();
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_NAME, "Mira Example", 0), RESV_REJECT_BAD_TEXT);
    r = *rvfx_rejected(rvfx_fact(0));
    CHECK_EQ_U64(t, r.change, 1);
    CHECK_EQ_U64(t, r.field, RESV_TEXT_NAME);
    CHECK_EQ_U64(t, r.command, RESV_REQUEST_TEXT);
    CHECK(t, memcmp(r.id, rvfx_mirror(&g_st, 1)->core.id, 16) == 0);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_REASON, long_reason, 1), RESV_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_REASON, long_reason, 0), 0);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_REASON, long_reason, 1), 0);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_REASON, long_reason, 2), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_REASON, "Guest called", 0), 0);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_REASON, "Guest called", 0), RESV_REJECT_BAD_TEXT);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_REASON), "Guest called"));
}

static void t_settled_changes_take_no_texts(ctest_t *t) {
    open_night();
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    CHECK_EQ_U64(t, ask_cancel(2), 2);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: no such row"), 1);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_REASON, "Guest called", 0), RESV_REJECT_NOT_WAITING);
    CHECK_EQ_U64(t, reason_part(2, RESV_TEXT_REASON, "Guest called", 0), 0);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 2), 1);
    CHECK_EQ_U64(t, reason_part(2, RESV_TEXT_REASON, "Again", 0), RESV_REJECT_NOT_WAITING);
}

static void t_apply_checks_in_order_and_is_idempotent(ctest_t *t) {
    resv_outcome_t o = rvfx_outcome(1, NULL);
    open_night();
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    o.kind = RESV_CANCEL;
    CHECK_EQ_U64(t, refusal(RESV_APPLY, &o, sizeof o), RESV_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 5), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_UNKNOWN);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_NOT_READY);
    CHECK_EQ_U64(t, reason_part(1, RESV_TEXT_REASON, "Guest called", 0), 0);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_APPLIED);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->kind, RESV_CANCEL);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->fields, RESV_F_STATUS);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->texts, RESV_T_REASON);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->applies, 1);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 0);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.status, RESV_CANCELLED);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_REASON), "Guest called"));
}

static void t_apply_of_a_failed_change_is_not_waiting(ctest_t *t) {
    open_night();
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: no such row"), 1);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_NOT_WAITING);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: no such row"), 0);
}

static void t_fail_checks_in_order(ctest_t *t) {
    resv_outcome_t o = rvfx_outcome(1, "website: table taken");
    open_night();
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    o.applies = 1;
    CHECK_EQ_U64(t, refusal(RESV_FAIL, &o, sizeof o), RESV_REJECT_BAD_FIELD);
    o = rvfx_outcome(1, "website: table taken");
    o.resv[3] = 1;
    CHECK_EQ_U64(t, refusal(RESV_FAIL, &o, sizeof o), RESV_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, ""), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "\xff"), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_BAD_TEXT);
    o = rvfx_outcome(1, "website");
    o.reason[20] = 'x';
    CHECK_EQ_U64(t, refusal(RESV_FAIL, &o, sizeof o), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 4, "website: no such row"), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_UNKNOWN);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: no such row"), 1);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->applies, 0);
    CHECK_EQ_STR(t, rvfx_outcome_of(rvfx_fact(0))->reason, "website: no such row");
}

static void t_fail_of_an_applied_change_is_not_waiting(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    open_night();
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: no such row"), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_NOT_WAITING);
    CHECK_EQ_U64(t, rvfx_mirror(&g_st, 1)->core.party, 5);
}

static void t_the_tick_fails_incomplete_changes_two_at_a_time(ctest_t *t) {
    unsigned resv;
    open_night();
    for (resv = 3; resv <= 7; resv++) (void)rvfx_seed_row(&g_st, resv, 1, "booth-9");
    for (resv = 3; resv <= 7; resv++) CHECK_EQ_U64(t, ask_cancel(resv), resv - 2);
    CHECK_EQ_U64(t, reason_part(2, RESV_TEXT_REASON, "Guest called", 0), 0);
    CHECK_EQ_U64(t, rvfx_tick(&g_st), 2);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(1))->change, 3);
    CHECK_EQ_U64(t, rvfx_fact(1)->h.mono_ms, 9000);
    CHECK_EQ_U64(t, rvfx_tick(&g_st), 2);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(1))->change, 5);
    CHECK_EQ_U64(t, rvfx_tick(&g_st), 0);
    CHECK_EQ_U64(t, resv_change(&g_st.core, 2)->state, RESV_CHANGE_WAITING);
}

static ev_t g_out[RESV_TICK_FAILS];

static void t_the_tick_ignores_other_inputs(ctest_t *t) {
    rx_emit_t emit = {g_out, 0, RESV_TICK_FAILS};
    const void *slices[2] = {&g_st.core, &g_st.texts};
    ev_t e;
    open_night();
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    e = rvfx_ev(RESV_DROP, g_st.core.rec[0].core.id, 16);
    resv_tick_react(slices, &e, &emit);
    resv_tick_react(NULL, &e, &emit);
    e.h.type = CLUB_TICK;
    e.h.ver = 2;
    resv_tick_react(slices, &e, &emit);
    CHECK_EQ_U64(t, emit.n, 0);
    CHECK_EQ_U64(t, rvfx_tick(&g_st), 1);
}

static void t_the_queue_yields_the_oldest_ready_change_first(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    resv_outbound_t out;
    open_night();
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 2);
    CHECK_EQ_U64(t, ask_cancel(2), 3);
    CHECK(t, resv_next_change(&g_st.core, &g_st.texts, &out));
    CHECK_EQ_U64(t, out.request.change, 1);
    CHECK(t, !resv_outbound(&g_st.core, &g_st.texts, 3, &out));
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: table taken"), 1);
    CHECK(t, resv_next_change(&g_st.core, &g_st.texts, &out));
    CHECK_EQ_U64(t, out.request.change, 2);
    CHECK_EQ_U64(t, reason_part(3, RESV_TEXT_REASON, "Guest called", 0), 0);
    CHECK(t, resv_outbound(&g_st.core, &g_st.texts, 3, &out));
    CHECK_EQ_U64(t, out.request.kind, RESV_CANCEL);
    CHECK(t, rvfx_str_is(out.text[RESV_TEXT_REASON - 1], "Guest called"));
    CHECK_EQ_U64(t, out.text[RESV_TEXT_NAME - 1].len, 0);
    CHECK(t, !resv_next_change(NULL, &g_st.texts, &out));
    CHECK(t, !resv_outbound(&g_st.core, NULL, 3, &out));
}

static void t_a_booking_hands_out_its_guest_texts(ctest_t *t) {
    resv_request_t r = rvfx_book(1, "terrace-3", 2, 1320, RESV_T_NAME | RESV_T_PHONE);
    rvfx_texts_t guest = {{"Ben Sample", "+000 000 0303", NULL, NULL, NULL}};
    resv_outbound_t out;
    open_night();
    CHECK_EQ_U64(t, rvfx_ask_with_texts(&g_st, &r, &guest), 1);
    CHECK(t, resv_next_change(&g_st.core, &g_st.texts, &out));
    CHECK_EQ_U64(t, out.request.kind, RESV_BOOK);
    CHECK_EQ_U64(t, out.request.party, 2);
    CHECK(t, rvfx_str_is(out.text[RESV_TEXT_NAME - 1], "Ben Sample"));
    CHECK(t, rvfx_str_is(out.text[RESV_TEXT_PHONE - 1], "+000 000 0303"));
    CHECK(t, rvfx_str_is(resv_view_text(&g_st.core, &g_st.texts, out.request.resv, RESV_TEXT_PHONE), "+000 000 0303"));
}

CTEST_SUITE("resv_lifecycle",
    {"request_text_refuses_malformed_and_unknown_owners", t_request_text_refuses_malformed_and_unknown_owners},
    {"request_text_refuses_texts_the_change_does_not_take", t_request_text_refuses_texts_the_change_does_not_take},
    {"settled_changes_take_no_texts", t_settled_changes_take_no_texts},
    {"apply_checks_in_order_and_is_idempotent", t_apply_checks_in_order_and_is_idempotent},
    {"apply_of_a_failed_change_is_not_waiting", t_apply_of_a_failed_change_is_not_waiting},
    {"fail_checks_in_order", t_fail_checks_in_order},
    {"fail_of_an_applied_change_is_not_waiting", t_fail_of_an_applied_change_is_not_waiting},
    {"the_tick_fails_incomplete_changes_two_at_a_time", t_the_tick_fails_incomplete_changes_two_at_a_time},
    {"the_tick_ignores_other_inputs", t_the_tick_ignores_other_inputs},
    {"the_queue_yields_the_oldest_ready_change_first", t_the_queue_yields_the_oldest_ready_change_first},
    {"a_booking_hands_out_its_guest_texts", t_a_booking_hands_out_its_guest_texts})
