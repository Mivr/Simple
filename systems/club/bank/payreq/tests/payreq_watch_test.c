#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum { AMOUNT = 60000, WATCH_AT = PRFX_NOW_UTC + 2 * PRFX_DAY_S, GAP = 500, SMALL_GAP = 250 };

static const char k_reason[] = "Sound rental for June";

static prfx_world_t g_world;
static notify_raise_t g_raised;

static uint32_t open_due(int32_t due_day) {
    return prfx_open(&g_world.desk, AMOUNT, due_day, k_reason);
}

static unsigned tick(int64_t now_utc) {
    return prfx_watch_and_open(&g_world, now_utc, &g_raised);
}

static int32_t tonight(void) {
    return prfx_tonight(WATCH_AT);
}

static void gap_on(uint32_t sale, int32_t night, int32_t viva_cents, int32_t fiscal_cents) {
    prfx_viva_sale(&g_world, sale, night, viva_cents);
    if (fiscal_cents > 0) prfx_fiscal_card(&g_world, sale + 100u, night, fiscal_cents);
}

static void read_up_to_tonight(void) {
    prfx_marks(&g_world, prfx_night_start(tonight()), prfx_night_start(tonight()));
}

static bool titled(const char *expected) {
    char padded[NOTIFY_TITLE_BYTES];
    memset(padded, 0, sizeof padded);
    memcpy(padded, expected, strlen(expected));
    return memcmp(g_raised.title, padded, sizeof padded) == 0;
}

static bool about(uint16_t kind, uint32_t number) {
    uint8_t subject[CLUB_ID_BYTES];
    club_id_from_u32(subject, number);
    return g_raised.kind == kind && memcmp(g_raised.subject, subject, CLUB_ID_BYTES) == 0;
}

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
}

static void t_an_overdue_request_raises_once(ctest_t *test) {
    ev_t out[PAYREQ_WATCH_MAX_EMIT];
    reset();
    CHECK_EQ_U64(test, open_due(prfx_today()), 1);
    CHECK_EQ_U64(test, prfx_watch(&g_world, WATCH_AT, out), 1);
    CHECK_EQ_U64(test, out[0].h.type, NOTIFY_RAISE);
    CHECK_EQ_U64(test, out[0].h.corr, 77);
    CHECK_EQ_U64(test, out[0].h.mono_ms, 4200);
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK(test, about(NOTIFY_KIND_PAYMENT_OVERDUE, 1));
    CHECK_EQ_U64(test, g_raised.subsystem, 0x0C);
    CHECK_EQ_I64(test, g_raised.night, 0);
    CHECK_EQ_U64(test, g_raised.raised_utc, WATCH_AT);
    CHECK_EQ_I64(test, g_raised.amount_cents, AMOUNT);
    CHECK(test, titled("Payment 1 overdue"));
    CHECK_EQ_U64(test, notify_count(&g_world.notify), 1);
    CHECK_EQ_U64(test, tick(WATCH_AT + 1), 0);
    CHECK_EQ_U64(test, tick(WATCH_AT + PRFX_DAY_S), 0);
}

static void t_the_due_day_itself_is_not_overdue(ctest_t *test) {
    reset();
    CHECK_EQ_U64(test, open_due(prfx_today() + 1), 1);
    CHECK_EQ_U64(test, tick(PRFX_NOW_UTC + PRFX_DAY_S), 0);
    CHECK_EQ_U64(test, tick(PRFX_NOW_UTC + 2 * PRFX_DAY_S), 1);
    CHECK(test, about(NOTIFY_KIND_PAYMENT_OVERDUE, 1));
}

static void t_two_overdue_requests_raise_over_two_ticks(ctest_t *test) {
    reset();
    CHECK_EQ_U64(test, open_due(prfx_today()), 1);
    CHECK_EQ_U64(test, open_due(prfx_today()), 2);
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK(test, about(NOTIFY_KIND_PAYMENT_OVERDUE, 1));
    CHECK_EQ_U64(test, tick(WATCH_AT + 1), 1);
    CHECK(test, about(NOTIFY_KIND_PAYMENT_OVERDUE, 2));
    CHECK(test, titled("Payment 2 overdue"));
    CHECK_EQ_U64(test, tick(WATCH_AT + 2), 0);
    CHECK_EQ_U64(test, notify_count(&g_world.notify), 2);
}

static void t_paid_and_cancelled_requests_are_not_raised(ctest_t *test) {
    payreq_paid_t paid = prfx_paid(1, prfx_today());
    payreq_cancel_t cancel = prfx_cancel(2);
    ev_t out[PRFX_FACTS_CAP];
    reset();
    CHECK_EQ_U64(test, open_due(prfx_today()), 1);
    CHECK_EQ_U64(test, open_due(prfx_today()), 2);
    CHECK_EQ_U64(test, open_due(prfx_today()), 3);
    CHECK_EQ_U64(test, prfx_run(&g_world.desk, PAYREQ_MARK_PAID, &paid, sizeof paid, out), 1);
    CHECK_EQ_U64(test, prfx_run(&g_world.desk, PAYREQ_CANCEL, &cancel, sizeof cancel, out), 1);
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK(test, about(NOTIFY_KIND_PAYMENT_OVERDUE, 3));
    CHECK_EQ_U64(test, tick(WATCH_AT + 1), 0);
}

static void t_a_gap_raises_once_per_night(ctest_t *test) {
    reset();
    gap_on(1, tonight() - 3, 2000 + GAP, 2000);
    gap_on(2, tonight() - 2, 900 + SMALL_GAP, 900);
    read_up_to_tonight();
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK(test, about(NOTIFY_KIND_CARD_GAP, (uint32_t)(tonight() - 3)));
    CHECK_EQ_U64(test, g_raised.subsystem, 0x0C);
    CHECK_EQ_I64(test, g_raised.night, tonight() - 3);
    CHECK_EQ_I64(test, g_raised.amount_cents, GAP);
    CHECK_EQ_U64(test, g_raised.raised_utc, WATCH_AT);
    CHECK(test, titled("Card gap 2026-06-08"));
    CHECK_EQ_U64(test, tick(WATCH_AT + 1), 1);
    CHECK(test, about(NOTIFY_KIND_CARD_GAP, (uint32_t)(tonight() - 2)));
    CHECK_EQ_I64(test, g_raised.amount_cents, SMALL_GAP);
    CHECK(test, titled("Card gap 2026-06-09"));
    CHECK_EQ_U64(test, tick(WATCH_AT + 2), 0);
}

static unsigned tick_with_marks(int32_t night, int64_t viva_short_s, int64_t fiscal_short_s) {
    reset();
    gap_on(1, night, GAP * 3, 0);
    prfx_marks(&g_world, prfx_night_start(night + 1) - viva_short_s, prfx_night_start(night + 1) - fiscal_short_s);
    return tick(WATCH_AT);
}

static void t_a_night_that_is_not_final_is_not_raised(ctest_t *test) {
    int32_t night = tonight() - 1;
    CHECK_EQ_U64(test, tick_with_marks(night, 1, 0), 0);
    CHECK_EQ_U64(test, tick_with_marks(night, 0, 1), 0);
    CHECK_EQ_U64(test, tick_with_marks(night, 0, 0), 1);
    CHECK(test, about(NOTIFY_KIND_CARD_GAP, (uint32_t)night));
    reset();
    gap_on(1, night, GAP * 3, 0);
    CHECK_EQ_U64(test, tick(WATCH_AT), 0);
    read_up_to_tonight();
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK(test, about(NOTIFY_KIND_CARD_GAP, (uint32_t)night));
    CHECK_EQ_I64(test, g_raised.amount_cents, GAP * 3);
}

static void t_a_difference_of_one_euro_is_no_gap(ctest_t *test) {
    reset();
    gap_on(1, tonight() - 5, 1500, 1400);
    gap_on(2, tonight() - 4, 1501, 1400);
    gap_on(3, tonight() - 3, 1400, 1500);
    read_up_to_tonight();
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK(test, about(NOTIFY_KIND_CARD_GAP, (uint32_t)(tonight() - 4)));
    CHECK_EQ_I64(test, g_raised.amount_cents, 101);
    CHECK_EQ_U64(test, tick(WATCH_AT + 1), 0);
}

static void t_only_the_last_fourteen_nights_are_watched(ctest_t *test) {
    reset();
    gap_on(1, tonight() - PAYREQ_GAP_LOOKBACK_NIGHTS - 1, GAP, 0);
    gap_on(2, tonight() - PAYREQ_GAP_LOOKBACK_NIGHTS, GAP, 0);
    gap_on(3, tonight(), GAP, 0);
    prfx_marks(&g_world, prfx_night_start(tonight() + 1), prfx_night_start(tonight() + 1));
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK(test, about(NOTIFY_KIND_CARD_GAP, (uint32_t)(tonight() - PAYREQ_GAP_LOOKBACK_NIGHTS)));
    CHECK_EQ_U64(test, tick(WATCH_AT + 1), 0);
}

static void t_overdue_comes_before_a_gap_in_one_tick(ctest_t *test) {
    reset();
    gap_on(1, tonight() - 1, GAP, 0);
    read_up_to_tonight();
    CHECK_EQ_U64(test, open_due(prfx_today()), 1);
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK(test, about(NOTIFY_KIND_PAYMENT_OVERDUE, 1));
    CHECK_EQ_U64(test, tick(WATCH_AT + 1), 1);
    CHECK(test, about(NOTIFY_KIND_CARD_GAP, (uint32_t)(tonight() - 1)));
    CHECK_EQ_U64(test, tick(WATCH_AT + 2), 0);
    CHECK_EQ_U64(test, notify_count(&g_world.notify), 2);
}

static void t_bad_ticks_and_other_inputs_raise_nothing(ctest_t *test) {
    payreq_request_t request = prfx_request(AMOUNT, prfx_today(), 4, prfx_iban_bg);
    ev_t command = prfx_ev(PAYREQ_REQUEST, &request, sizeof request);
    ev_t out[PAYREQ_WATCH_MAX_EMIT];
    const void *slices[4] = {&g_world.desk.slice, &g_world.cardpay, &g_world.sales, NULL};
    rx_emit_t emit = {out, 0, PAYREQ_WATCH_MAX_EMIT};
    ev_t good_tick = prfx_tick(WATCH_AT);
    reset();
    CHECK_EQ_U64(test, open_due(prfx_today()), 1);
    CHECK_EQ_U64(test, prfx_watch(&g_world, 0, out), 0);
    CHECK_EQ_U64(test, prfx_watch(&g_world, -WATCH_AT, out), 0);
    payreq_watch(slices, &good_tick, &emit);
    slices[3] = &g_world.notify;
    payreq_watch(slices, &command, &emit);
    payreq_watch(NULL, &good_tick, &emit);
    payreq_watch(slices, NULL, &emit);
    payreq_watch(slices, &good_tick, NULL);
    CHECK_EQ_U64(test, emit.n, 0);
    payreq_watch(slices, &good_tick, &emit);
    CHECK_EQ_U64(test, emit.n, 1);
}

CTEST_SUITE("payreq_watch",
    {"an_overdue_request_raises_once", t_an_overdue_request_raises_once},
    {"the_due_day_itself_is_not_overdue", t_the_due_day_itself_is_not_overdue},
    {"two_overdue_requests_raise_over_two_ticks", t_two_overdue_requests_raise_over_two_ticks},
    {"paid_and_cancelled_requests_are_not_raised", t_paid_and_cancelled_requests_are_not_raised},
    {"a_gap_raises_once_per_night", t_a_gap_raises_once_per_night},
    {"a_night_that_is_not_final_is_not_raised", t_a_night_that_is_not_final_is_not_raised},
    {"a_difference_of_one_euro_is_no_gap", t_a_difference_of_one_euro_is_no_gap},
    {"only_the_last_fourteen_nights_are_watched", t_only_the_last_fourteen_nights_are_watched},
    {"overdue_comes_before_a_gap_in_one_tick", t_overdue_comes_before_a_gap_in_one_tick},
    {"bad_ticks_and_other_inputs_raise_nothing", t_bad_ticks_and_other_inputs_raise_nothing})
