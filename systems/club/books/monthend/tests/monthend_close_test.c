#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthend/tests/mefx.h"

static monthend_slice_t g_slice;
static ev_t g_out[MEFX_FACTS_CAP];

static const char k_why[] = "A late supplier invoice for the month";

static int32_t october(void) {
    return mefx_month("2026-10");
}

static uint8_t fresh(monthend_close_t closing) {
    memset(&g_slice, 0, sizeof g_slice);
    return mefx_close_outcome(&g_slice, &closing);
}

static uint8_t close_again(monthend_close_t closing) {
    return mefx_close_outcome(&g_slice, &closing);
}

static uint8_t reopen(monthend_reopen_t reopening) {
    return mefx_reopen_outcome(&g_slice, &reopening);
}

static monthend_close_t closing_at(int32_t month_first, int32_t day_of_next_month, int32_t second_of_day) {
    monthend_close_t closing = mefx_close(month_first);
    int32_t day = mefx_day_of(eutime_month_next(month_first), day_of_next_month);
    closing.decided_utc = mefx_local_utc(day, second_of_day);
    return closing;
}

static void t_a_close_stores_the_closer_the_time_and_the_figures(ctest_t *test) {
    monthend_close_t closing = mefx_close(october());
    const monthend_month_t *month;
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, mefx_emitted(mefx_run(&g_slice, MONTHEND_CLOSE, &closing, sizeof closing, g_out), g_out,
                             MONTHEND_CLOSED));
    month = monthend_month(&g_slice, october());
    CHECK(test, month != NULL);
    CHECK_EQ_U64(test, month->state, MONTHEND_STATE_CLOSED);
    CHECK_EQ_U64(test, month->closes, 1);
    CHECK_EQ_U64(test, month->reopens, 0);
    CHECK_EQ_U64(test, month->closed_by, MEFX_PERSON);
    CHECK_EQ_I64(test, month->closed_utc, closing.decided_utc);
    CHECK_EQ_MEM(test, &month->figures, sizeof month->figures, &closing.figures, sizeof closing.figures);
    CHECK_EQ_U64(test, g_slice.n_months, 1);
}

static void t_every_day_of_a_closed_month_is_closed(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(mefx_close(october())), MEFX_ACCEPTED);
    CHECK(test, monthend_month_closed(&g_slice, october()));
    CHECK(test, monthend_month_closed(&g_slice, mefx_day_of(october(), 17)));
    CHECK(test, monthend_month_closed(&g_slice, mefx_day_of(october(), 31)));
    CHECK(test, !monthend_month_closed(&g_slice, october() - 1));
    CHECK(test, !monthend_month_closed(&g_slice, mefx_month("2026-11")));
    CHECK(test, !monthend_month_closed(&g_slice, MONTHEND_DAY_MAX + 40));
    CHECK(test, monthend_month(&g_slice, mefx_day_of(october(), 2)) == NULL);
}

static void t_close_and_reopen_cycles_count_closes_and_reopens(ctest_t *test) {
    monthend_close_t second = mefx_close(october());
    const monthend_month_t *month;
    second.decided_utc += 3 * MEFX_DAY_S;
    second.figures.cash_net_cents = -40000;
    CHECK_EQ_U64(test, fresh(mefx_close(october())), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, reopen(mefx_reopen(october(), k_why)), MEFX_ACCEPTED);
    month = monthend_month(&g_slice, october());
    CHECK_EQ_U64(test, month->state, MONTHEND_STATE_OPEN);
    CHECK_EQ_U64(test, month->reopened_by, MEFX_OTHER_PERSON);
    CHECK_EQ_I64(test, month->reopened_utc, mefx_reopen(october(), k_why).decided_utc);
    CHECK(test, !monthend_month_closed(&g_slice, october()));
    CHECK_EQ_U64(test, close_again(second), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, reopen(mefx_reopen(october(), "Twice")), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, close_again(second), MEFX_ACCEPTED);
    month = monthend_month(&g_slice, october());
    CHECK_EQ_U64(test, month->closes, 3);
    CHECK_EQ_U64(test, month->reopens, 2);
    CHECK_EQ_I64(test, month->figures.cash_net_cents, -40000);
    CHECK_EQ_I64(test, month->closed_utc, second.decided_utc);
    CHECK_EQ_U64(test, g_slice.n_months, 1);
}

static void t_month_rows_stay_in_ascending_order(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(mefx_close(mefx_month("2026-08"))), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, close_again(mefx_close(mefx_month("2025-12"))), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, close_again(mefx_close(mefx_month("2026-10"))), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, close_again(mefx_close(mefx_month("2026-01"))), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, g_slice.n_months, 4);
    CHECK_EQ_I64(test, g_slice.months[0].month_day, mefx_month("2025-12"));
    CHECK_EQ_I64(test, g_slice.months[1].month_day, mefx_month("2026-01"));
    CHECK_EQ_I64(test, g_slice.months[2].month_day, mefx_month("2026-08"));
    CHECK_EQ_I64(test, g_slice.months[3].month_day, mefx_month("2026-10"));
    CHECK(test, monthend_month_closed(&g_slice, mefx_day_of(mefx_month("2026-01"), 9)));
    CHECK(test, !monthend_month_closed(&g_slice, mefx_month("2026-09")));
}

static void t_close_field_month_and_state_errors(ctest_t *test) {
    monthend_close_t closing = mefx_close(october());
    closing.person = 0;
    CHECK_EQ_U64(test, fresh(closing), MONTHEND_REJECT_BAD_FIELD);
    closing = mefx_close(october());
    closing.decided_utc = -5;
    CHECK_EQ_U64(test, fresh(closing), MONTHEND_REJECT_BAD_FIELD);
    closing = mefx_close(october());
    closing.month_day = october() + 4;
    CHECK_EQ_U64(test, fresh(closing), MONTHEND_REJECT_BAD_MONTH);
    closing = mefx_close(october());
    closing.month_day = MONTHEND_DAY_MAX + 1;
    CHECK_EQ_U64(test, fresh(closing), MONTHEND_REJECT_BAD_MONTH);
    closing = mefx_close(october());
    closing.decided_utc = mefx_local_utc(mefx_day_of(october(), 20), MEFX_NOON_S) - 40 * MEFX_DAY_S;
    CHECK_EQ_U64(test, fresh(closing), MONTHEND_REJECT_BAD_MONTH);
    CHECK_EQ_U64(test, fresh(mefx_close(october())), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, close_again(mefx_close(october())), MONTHEND_REJECT_ALREADY);
    CHECK_EQ_U64(test, g_slice.n_rejected, 1);
}

static void t_a_close_in_the_month_itself_is_too_early(ctest_t *test) {
    monthend_close_t closing = mefx_close(october());
    closing.decided_utc = mefx_local_utc(mefx_day_of(october(), 31), MEFX_LAST_SECOND);
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, mefx_refused_with(mefx_run(&g_slice, MONTHEND_CLOSE, &closing, sizeof closing, g_out), g_out,
                                  MONTHEND_REJECT_TOO_EARLY));
    CHECK_EQ_I64(test, mefx_rejected(&g_out[0]).month_day, october());
    CHECK_EQ_U64(test, mefx_rejected(&g_out[0]).command, MONTHEND_CLOSE);
    CHECK_EQ_U64(test, mefx_rejected(&g_out[0]).item, 0);
    CHECK(test, monthend_month(&g_slice, october()) == NULL);
    CHECK_EQ_U64(test, g_slice.n_rejected, 1);
}

static void t_the_close_opens_at_midnight_of_the_eighth_in_winter(ctest_t *test) {
    int32_t november = mefx_month("2026-11");
    CHECK_EQ_U64(test, fresh(closing_at(november, 7, MEFX_LAST_SECOND - 59)), MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_U64(test, fresh(closing_at(november, 7, MEFX_LAST_SECOND)), MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_U64(test, fresh(closing_at(november, 8, 0)), MEFX_ACCEPTED);
    CHECK_EQ_I64(test, eutime_offset_s(closing_at(november, 8, 0).decided_utc, CLUB_UTC_OFFSET_S), 7200);
}

static void t_the_close_opens_at_midnight_of_the_eighth_in_summer(ctest_t *test) {
    int32_t june = mefx_month("2026-06");
    CHECK_EQ_U64(test, fresh(closing_at(june, 7, MEFX_LAST_SECOND - 59)), MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_U64(test, fresh(closing_at(june, 7, MEFX_LAST_SECOND)), MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_U64(test, fresh(closing_at(june, 8, 0)), MEFX_ACCEPTED);
    CHECK_EQ_I64(test, eutime_offset_s(closing_at(june, 8, 0).decided_utc, CLUB_UTC_OFFSET_S), 10800);
}

static void t_reopen_errors(ctest_t *test) {
    monthend_reopen_t reopening = mefx_reopen(october(), k_why);
    memset(&g_slice, 0, sizeof g_slice);
    CHECK_EQ_U64(test, reopen(reopening), MONTHEND_REJECT_NOT_CLOSED);
    CHECK(test, mefx_close_month(&g_slice, october()));
    CHECK_EQ_U64(test, reopen(mefx_reopen(october(), NULL)), MONTHEND_REJECT_BAD_FIELD);
    reopening.note[1] = (char)0xFF;
    CHECK_EQ_U64(test, reopen(reopening), MONTHEND_REJECT_BAD_FIELD);
    reopening = mefx_reopen(october(), k_why);
    reopening.person = 0;
    CHECK_EQ_U64(test, reopen(reopening), MONTHEND_REJECT_BAD_FIELD);
    reopening = mefx_reopen(october(), k_why);
    reopening.month_day = october() + 1;
    CHECK_EQ_U64(test, reopen(reopening), MONTHEND_REJECT_BAD_MONTH);
    reopening = mefx_reopen(mefx_month("2026-09"), k_why);
    CHECK_EQ_U64(test, reopen(reopening), MONTHEND_REJECT_NOT_CLOSED);
    CHECK_EQ_U64(test, reopen(mefx_reopen(october(), "Fifty-six bytes of a reason to reopen this month, typed.")),
                 MEFX_ACCEPTED);
    CHECK_EQ_U64(test, reopen(mefx_reopen(october(), k_why)), MONTHEND_REJECT_NOT_CLOSED);
}

CTEST_SUITE("monthend_close",
    {"a_close_stores_the_closer_the_time_and_the_figures", t_a_close_stores_the_closer_the_time_and_the_figures},
    {"every_day_of_a_closed_month_is_closed", t_every_day_of_a_closed_month_is_closed},
    {"close_and_reopen_cycles_count_closes_and_reopens", t_close_and_reopen_cycles_count_closes_and_reopens},
    {"month_rows_stay_in_ascending_order", t_month_rows_stay_in_ascending_order},
    {"close_field_month_and_state_errors", t_close_field_month_and_state_errors},
    {"a_close_in_the_month_itself_is_too_early", t_a_close_in_the_month_itself_is_too_early},
    {"the_close_opens_at_midnight_of_the_eighth_in_winter", t_the_close_opens_at_midnight_of_the_eighth_in_winter},
    {"the_close_opens_at_midnight_of_the_eighth_in_summer", t_the_close_opens_at_midnight_of_the_eighth_in_summer},
    {"reopen_errors", t_reopen_errors})
