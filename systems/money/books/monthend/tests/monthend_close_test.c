#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static const char k_why[] = "A late supplier invoice for the month";

static int32_t october(void) {
    return world_month("2026-10");
}

static uint8_t fresh(world_close closing) {
    if (!monthend_bench_open()) return BENCH_ODD;
    return world_close_outcome(&closing);
}

static uint8_t close_again(world_close closing) {
    return world_close_outcome(&closing);
}

static world_reopen reopening;

static uint8_t reopen(int32_t month_first, const char *note) {
    world_reopen made = world_reopening(month_first, note);
    return world_reopen_outcome(&made);
}

static uint8_t reopen_changed(void) {
    return world_reopen_outcome(&reopening);
}

static world_close closing_at(int32_t month_first, int32_t day_of_next_month, int32_t second_of_day) {
    world_close closing = world_closing(month_first);
    int32_t day = world_day_of(eutime_month_next(month_first), day_of_next_month);
    closing.seconds = world_local_utc(day, second_of_day);
    return closing;
}

static void t_a_close_stores_the_closer_the_time_and_the_figures(ctest_t *test) {
    world_close closing = world_closing(october());
    const monthend_month_row *month;
    CHECK_EQ_U64(test, fresh(closing), BENCH_ACCEPTED);
    month = monthend_month_of(bench_months(), october());
    CHECK(test, month != NULL);
    CHECK_EQ_U64(test, month->state, MONTHEND_STATE_CLOSED);
    CHECK_EQ_U64(test, month->closes, 1);
    CHECK_EQ_U64(test, month->reopens, 0);
    CHECK_EQ_U64(test, month->closed_by, WORLD_PERSON);
    CHECK_EQ_I64(test, month->closed_utc, closing.seconds);
    CHECK_EQ_MEM(test, &month->figures, sizeof month->figures, &closing.fact.figures, sizeof closing.fact.figures);
    CHECK_EQ_U64(test, bench_months()->n_months, 1);
}

static void t_every_day_of_a_closed_month_is_closed(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(world_closing(october())), BENCH_ACCEPTED);
    CHECK(test, monthend_month_closed(bench_months(), october()));
    CHECK(test, monthend_month_closed(bench_months(), world_day_of(october(), 17)));
    CHECK(test, monthend_month_closed(bench_months(), world_day_of(october(), 31)));
    CHECK(test, !monthend_month_closed(bench_months(), october() - 1));
    CHECK(test, !monthend_month_closed(bench_months(), world_month("2026-11")));
    CHECK(test, !monthend_month_closed(bench_months(), BOOKS_DAY_MAX + 40));
    CHECK(test, monthend_month_of(bench_months(), world_day_of(october(), 2)) == NULL);
}

static void t_close_and_reopen_cycles_count_closes_and_reopens(ctest_t *test) {
    world_close second = world_closing(october());
    const monthend_month_row *month;
    second.seconds += 3 * WORLD_DAY_S;
    second.fact.figures.cash_net_cents = -40000;
    CHECK_EQ_U64(test, fresh(world_closing(october())), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, reopen(october(), k_why), BENCH_ACCEPTED);
    month = monthend_month_of(bench_months(), october());
    CHECK_EQ_U64(test, month->state, MONTHEND_STATE_OPEN);
    CHECK_EQ_U64(test, month->reopened_by, WORLD_OTHER_PERSON);
    reopening = world_reopening(october(), k_why);
    CHECK_EQ_I64(test, month->reopened_utc, reopening.seconds);
    CHECK(test, !monthend_month_closed(bench_months(), october()));
    CHECK_EQ_U64(test, close_again(second), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, reopen(october(), "Twice"), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, close_again(second), BENCH_ACCEPTED);
    month = monthend_month_of(bench_months(), october());
    CHECK_EQ_U64(test, month->closes, 3);
    CHECK_EQ_U64(test, month->reopens, 2);
    CHECK_EQ_I64(test, month->figures.cash_net_cents, -40000);
    CHECK_EQ_I64(test, month->closed_utc, second.seconds);
    CHECK_EQ_U64(test, bench_months()->n_months, 1);
}

static void t_month_rows_stay_in_ascending_order(ctest_t *test) {
    const monthend_months *months;
    CHECK_EQ_U64(test, fresh(world_closing(world_month("2026-08"))), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, close_again(world_closing(world_month("2025-12"))), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, close_again(world_closing(world_month("2026-10"))), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, close_again(world_closing(world_month("2026-01"))), BENCH_ACCEPTED);
    months = bench_months();
    CHECK_EQ_U64(test, months->n_months, 4);
    CHECK_EQ_I64(test, months->months[0].month_day, world_month("2025-12"));
    CHECK_EQ_I64(test, months->months[1].month_day, world_month("2026-01"));
    CHECK_EQ_I64(test, months->months[2].month_day, world_month("2026-08"));
    CHECK_EQ_I64(test, months->months[3].month_day, world_month("2026-10"));
    CHECK(test, monthend_month_closed(months, world_day_of(world_month("2026-01"), 9)));
    CHECK(test, !monthend_month_closed(months, world_month("2026-09")));
}

static void t_close_field_month_and_state_errors(ctest_t *test) {
    world_close closing = world_closing(october());
    closing.fact.person = 0;
    CHECK_EQ_U64(test, fresh(closing), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    closing = world_closing(october());
    closing.seconds = -5;
    CHECK_EQ_U64(test, fresh(closing), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    closing = world_closing(october());
    closing.fact.month_day = october() + 4;
    CHECK_EQ_U64(test, fresh(closing), BOOKS_MONTHEND_REJECT_BAD_MONTH);
    closing = world_closing(october());
    closing.fact.month_day = BOOKS_DAY_MAX + 1;
    CHECK_EQ_U64(test, fresh(closing), BOOKS_MONTHEND_REJECT_BAD_MONTH);
    closing = world_closing(october());
    closing.seconds = world_local_utc(world_day_of(october(), 20), WORLD_NOON_S) - 40 * WORLD_DAY_S;
    CHECK_EQ_U64(test, fresh(closing), BOOKS_MONTHEND_REJECT_BAD_MONTH);
    CHECK_EQ_U64(test, fresh(world_closing(october())), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, close_again(world_closing(october())), BOOKS_MONTHEND_REJECT_ALREADY);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 1);
}

static void t_a_close_in_the_month_itself_is_too_early(ctest_t *test) {
    world_close closing = world_closing(october());
    closing.seconds = world_local_utc(world_day_of(october(), 31), WORLD_LAST_SECOND);
    CHECK_EQ_U64(test, fresh(closing), BOOKS_MONTHEND_REJECT_TOO_EARLY);
    CHECK(test, monthend_month_of(bench_months(), october()) == NULL);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 1);
}

static void t_the_close_opens_at_midnight_of_the_eighth_in_winter(ctest_t *test) {
    int32_t november = world_month("2026-11");
    CHECK_EQ_U64(test, fresh(closing_at(november, 7, WORLD_LAST_SECOND - 59)), BOOKS_MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_U64(test, fresh(closing_at(november, 7, WORLD_LAST_SECOND)), BOOKS_MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_U64(test, fresh(closing_at(november, 8, 0)), BENCH_ACCEPTED);
    CHECK_EQ_I64(test, eutime_offset_s(closing_at(november, 8, 0).seconds, MONTHEND_UTC_OFFSET_S), 7200);
}

static void t_the_close_opens_at_midnight_of_the_eighth_in_summer(ctest_t *test) {
    int32_t june = world_month("2026-06");
    CHECK_EQ_U64(test, fresh(closing_at(june, 7, WORLD_LAST_SECOND - 59)), BOOKS_MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_U64(test, fresh(closing_at(june, 7, WORLD_LAST_SECOND)), BOOKS_MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_U64(test, fresh(closing_at(june, 8, 0)), BENCH_ACCEPTED);
    CHECK_EQ_I64(test, eutime_offset_s(closing_at(june, 8, 0).seconds, MONTHEND_UTC_OFFSET_S), 10800);
}

static void t_reopen_errors(ctest_t *test) {
    CHECK(test, monthend_bench_open());
    CHECK_EQ_U64(test, reopen(october(), k_why), BOOKS_MONTHEND_REJECT_NOT_CLOSED);
    CHECK(test, world_close_month(october()));
    CHECK_EQ_U64(test, reopen(october(), NULL), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    reopening = world_reopening(october(), k_why);
    reopening.request.reason[1] = (char)0xFF;
    CHECK_EQ_U64(test, reopen_changed(), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    reopening = world_reopening(october(), k_why);
    reopening.request.call.ticket.person = 0;
    CHECK_EQ_U64(test, reopen_changed(), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    reopening = world_reopening(october(), k_why);
    reopening.request.month_day = october() + 1;
    CHECK_EQ_U64(test, reopen_changed(), BOOKS_MONTHEND_REJECT_BAD_MONTH);
    CHECK_EQ_U64(test, reopen(world_month("2026-09"), k_why), BOOKS_MONTHEND_REJECT_NOT_CLOSED);
    CHECK_EQ_U64(test, reopen(october(), "Fifty-six bytes of a reason to reopen this month, typed."), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, reopen(october(), k_why), BOOKS_MONTHEND_REJECT_NOT_CLOSED);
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
