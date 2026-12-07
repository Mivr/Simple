#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { WINDOW_DAYS = 60, OLDER_DAYS = 20 };

static uint32_t outputs(void) {
    return evtest_output_count(&bench_kit()->bench);
}

static bool quiet_at(int64_t now_s) {
    return watch_bench_tick(now_s) == EVTEST_OK && outputs() == 0;
}

static bool read_as(uint32_t invoice, int32_t issued_day, int32_t due_day) {
    invoices_reading_set reading = watch_bench_reading(invoice, issued_day, due_day);
    bench_words words = bench_words_of();
    return watch_bench_read(&reading, &words);
}

static uint32_t invoice_of_kind(uint8_t kind) {
    uint32_t made = watch_bench_add();
    invoices_reading_set reading = watch_bench_reading(made, bench_due() - 10, bench_due());
    bench_words words = bench_words_of();
    reading.kind = kind;
    if (made == 0 || !watch_bench_read(&reading, &words)) return 0;
    return made;
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
    CHECK_EQ_I64(test, watch_bench_rejected(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK(test, quiet_at(BENCH_NOW_S - OLDER_DAYS * BENCH_DAY_S));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S - BENCH_DAY_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    uint64_t seq;
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_I64(test, watch_bench_step_at(INVOICES_CLOCK_TICK, &tick, sizeof tick, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    seq = watch_bench_seq_of(MONEY_FOREIGN_NOTIFY_RAISE);
    CHECK(test, seq != 0);
    CHECK_EQ_I64(test, watch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, bench_only_refused_about(1));
}

static void t_the_due_day_itself_is_not_overdue(ctest_t *test) {
    int32_t due = bench_due();
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK(test, quiet_at(bench_day_start(due + 1) - 1));
    CHECK_EQ_I64(test, watch_bench_tick(bench_day_start(due + 1)), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_sixty_days_past_due_is_the_last_day(ctest_t *test) {
    int32_t due = bench_due();
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK(test, quiet_at(bench_day_start(due + WINDOW_DAYS + 1)));
    CHECK_EQ_I64(test, watch_bench_tick(bench_day_start(due + WINDOW_DAYS + 1) - 1), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_a_due_day_before_the_file_arrived_is_never_raised(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_add_at(bench_day_start(bench_due() + 1)), 1);
    CHECK(test, read_as(1, bench_due() - 10, bench_due()));
    CHECK(test, quiet_at(BENCH_NOW_S));
    CHECK_EQ_U64(test, bench_add_at(bench_day_start(bench_due()) + 60), 2);
    CHECK(test, read_as(2, bench_due() - 10, bench_due()));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(2));
}

static void t_only_read_invoices_and_debit_notes_are_raised(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, invoice_of_kind(INVOICES_KIND_CREDIT_NOTE), 1);
    CHECK_EQ_U64(test, invoice_of_kind(INVOICES_KIND_PROFORMA), 2);
    CHECK_EQ_U64(test, watch_bench_add(), 3);
    CHECK(test, quiet_at(BENCH_NOW_S));
    CHECK_EQ_U64(test, invoice_of_kind(INVOICES_KIND_DEBIT_NOTE), 4);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(4));
}

static void t_a_live_ledger_entry_holds_the_raise_and_a_voided_one_not(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    bench_put_entry(3, false);
    CHECK_EQ_I64(test, bench_preset_ledger(), EVTEST_OK);
    CHECK(test, watch_bench_link(1, INVOICES_PAID_BY_LEDGER, 3));
    CHECK(test, quiet_at(BENCH_NOW_S));
    bench_put_entry(3, true);
    CHECK_EQ_I64(test, bench_preset_ledger(), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_paid_elsewhere_or_printed_paid_is_not_raised(ctest_t *test) {
    invoices_reading_set reading;
    bench_words words = bench_words_of();
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK(test, watch_bench_link(1, INVOICES_PAID_ELSEWHERE, 0));
    CHECK_EQ_U64(test, watch_bench_add(), 2);
    reading = watch_bench_reading(2, bench_due() - 10, bench_due());
    reading.flags = INVOICES_FLAG_PRINTED_PAID;
    CHECK(test, watch_bench_read(&reading, &words));
    CHECK(test, quiet_at(BENCH_NOW_S));
}

static void t_without_a_due_day_it_is_overdue_after_fourteen_days(ctest_t *test) {
    int32_t issued = watch_bench_today() - 20;
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_add_at(bench_day_start(issued)), 1);
    CHECK(test, read_as(1, issued, 0));
    CHECK(test, quiet_at(bench_day_start(issued + 15) - 1));
    CHECK_EQ_I64(test, watch_bench_tick(bench_day_start(issued + 15)), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_a_tick_past_the_old_time_range_decides_nothing(ctest_t *test) {
    int64_t past = (int64_t)UINT32_MAX + 1;
    money_invoices_slice *slice;
    money_invoices_record *record;
    CHECK(test, watch_bench_open());
    slice = bench_world_invoices();
    bench_put_overdue(slice, 1);
    record = &slice->records[0];
    record->due_day = eutime_local_day(past, WATCH_UTC_OFFSET_S) - 5;
    record->issued_day = record->due_day - 10;
    record->seen_utc = 0;
    CHECK_EQ_I64(test, bench_preset_invoices(), EVTEST_OK);
    CHECK(test, quiet_at(past));
    CHECK_EQ_I64(test, watch_bench_tick(past - 1), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

CTEST_SUITE("watch_time",
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it",
             t_a_step_of_unknown_time_decides_nothing_that_needs_it},
            {"the_due_day_itself_is_not_overdue", t_the_due_day_itself_is_not_overdue},
            {"sixty_days_past_due_is_the_last_day", t_sixty_days_past_due_is_the_last_day},
            {"a_due_day_before_the_file_arrived_is_never_raised", t_a_due_day_before_the_file_arrived_is_never_raised},
            {"only_read_invoices_and_debit_notes_are_raised", t_only_read_invoices_and_debit_notes_are_raised},
            {"a_live_ledger_entry_holds_the_raise_and_a_voided_one_not",
             t_a_live_ledger_entry_holds_the_raise_and_a_voided_one_not},
            {"paid_elsewhere_or_printed_paid_is_not_raised", t_paid_elsewhere_or_printed_paid_is_not_raised},
            {"without_a_due_day_it_is_overdue_after_fourteen_days",
             t_without_a_due_day_it_is_overdue_after_fourteen_days},
            {"a_tick_past_the_old_time_range_decides_nothing", t_a_tick_past_the_old_time_range_decides_nothing})
