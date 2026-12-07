#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/watch/tests/watch_direct.h"

enum { NO_RUN = 1000, BGN_GROSS = 85543, BGN_IN_EURO = 43737 };

static const char cyrillic_number[] = "Фактура №0000004711";

static uint32_t outputs(void) {
    return evtest_output_count(&bench_kit()->bench);
}

static void t_an_overdue_invoice_raises_once_with_its_payload(ctest_t *test) {
    notify_raise raise;
    core_str_t title;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 1);
    CHECK(test, watch_bench_output(MONEY_FOREIGN_NOTIFY_RAISE, 0, &head, &payload));
    CHECK_EQ_I64(test, head.time_us, watch_bench_us(BENCH_NOW_S));
    CHECK(test, watch_bench_raised(&raise, &title));
    CHECK(test, bench_raised_about(1));
    CHECK_EQ_I64(test, raise.night, 0);
    CHECK_EQ_I64(test, raise.amount_cents, BENCH_GROSS);
    CHECK(test, watch_bench_is(title, "Unpaid invoice 0000004711"));
    CHECK(test, bench_open_raised());
    CHECK(test, watch_raised(watch_bench_raises(), 1));
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S + 1), 0);
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S + BENCH_DAY_S), 0);
}

static void t_one_raise_per_tick_and_the_next_on_the_next_tick(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_U64(test, watch_bench_add(), 2);
    CHECK_EQ_U64(test, bench_overdue(), 3);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
    CHECK(test, bench_open_raised());
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S + 1), EVTEST_OK);
    CHECK(test, bench_raised_about(3));
    CHECK(test, bench_open_raised());
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S + 2), 0);
    CHECK(test, watch_raised(watch_bench_raises(), 1) && watch_raised(watch_bench_raises(), 3));
    CHECK(test, !watch_raised(watch_bench_raises(), 2));
}

static void t_two_twins_are_notified_once_each(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_U64(test, bench_overdue(), 2);
    CHECK_EQ_U64(test, money_invoices_twin(watch_bench_invoices(), 2), 1);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
    CHECK(test, bench_open_raised());
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S + 1), EVTEST_OK);
    CHECK(test, bench_raised_about(2));
    CHECK(test, bench_open_raised());
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S + 2), 0);
}

static void t_an_invoice_raised_before_is_skipped_for_the_next(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S), 1);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S + 1), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK_EQ_U64(test, bench_overdue(), 2);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S + 2), EVTEST_OK);
    CHECK(test, bench_raised_about(2));
}

static void t_requested_paid_and_cancelled_requests(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    watch_bench_put_request(1, MONEY_BANK_REQUESTED);
    CHECK_EQ_I64(test, watch_bench_preset_bank(), EVTEST_OK);
    CHECK(test, watch_bench_link(1, INVOICES_PAID_BY_REQUEST, 1));
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S), 0);
    watch_bench_put_request(1, MONEY_BANK_PAID);
    CHECK_EQ_I64(test, watch_bench_preset_bank(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S), 0);
    watch_bench_put_request(1, MONEY_BANK_CANCELLED);
    CHECK_EQ_I64(test, watch_bench_preset_bank(), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_the_title_is_cut_on_a_character_boundary(ctest_t *test) {
    bench_words words = bench_words_of();
    invoices_reading_set reading;
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, watch_bench_add(), 1);
    words.number = cyrillic_number;
    reading = watch_bench_reading(1, bench_due() - 10, bench_due());
    CHECK(test, watch_bench_read(&reading, &words));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, watch_bench_titled("Unpaid invoice Фактура "));
}

static void t_an_invoice_without_a_number_is_titled_by_its_id(ctest_t *test) {
    bench_words words = bench_words_of();
    invoices_reading_set reading;
    notify_raise raise;
    core_str_t title;
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, watch_bench_add(), 1);
    CHECK_EQ_U64(test, watch_bench_add(), 2);
    words.number = NULL;
    reading = watch_bench_reading(2, bench_due() - 10, bench_due());
    reading.currency = MONEY_INVOICES_CURRENCY_BGN;
    reading.gross_cents = BGN_GROSS;
    CHECK(test, watch_bench_read(&reading, &words));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, watch_bench_titled("Unpaid invoice #2"));
    CHECK(test, watch_bench_raised(&raise, &title));
    CHECK_EQ_I64(test, raise.amount_cents, BGN_IN_EURO);
}

static void t_nothing_without_slices_or_a_valid_time(ctest_t *test) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    evwire_report report;
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_I64(test, watch_bench_step_at(INVOICES_CLOCK_TICK, &tick, sizeof tick, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK_EQ_I64(test, watch_bench_tick((int64_t)UINT32_MAX + 1), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK_EQ_I64(test, watch_bench_step_at(INVOICES_CLOCK_TICK, &tick, sizeof tick, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
    CHECK_EQ_U64(test, watch_direct_open(&report), EVPLAN_OK);
    bench_put_overdue(watch_direct_invoices(), 1);
    watch_direct_drop_reads(true);
    CHECK(test, watch_direct_tick(watch_bench_us(BENCH_NOW_S)));
    CHECK_EQ_U64(test, watch_direct_total(), 0);
    watch_direct_drop_reads(false);
    CHECK(test, watch_direct_tick(watch_bench_us(BENCH_NOW_S)));
    CHECK(test, watch_direct_sound());
    CHECK_EQ_U64(test, watch_direct_count(DIRECT_RAISE), 1);
}

CTEST_SUITE("watch_tick",
            {"an_overdue_invoice_raises_once_with_its_payload", t_an_overdue_invoice_raises_once_with_its_payload},
            {"one_raise_per_tick_and_the_next_on_the_next_tick", t_one_raise_per_tick_and_the_next_on_the_next_tick},
            {"two_twins_are_notified_once_each", t_two_twins_are_notified_once_each},
            {"an_invoice_raised_before_is_skipped_for_the_next", t_an_invoice_raised_before_is_skipped_for_the_next},
            {"requested_paid_and_cancelled_requests", t_requested_paid_and_cancelled_requests},
            {"the_title_is_cut_on_a_character_boundary", t_the_title_is_cut_on_a_character_boundary},
            {"an_invoice_without_a_number_is_titled_by_its_id", t_an_invoice_without_a_number_is_titled_by_its_id},
            {"nothing_without_slices_or_a_valid_time", t_nothing_without_slices_or_a_valid_time})
