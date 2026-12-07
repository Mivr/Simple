#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { ODD_STATUS = 9 };

static uint32_t outputs(void) {
    return evtest_output_count(&bench_kit()->bench);
}

static money_invoices_record *overdue_at(money_invoices_slice *slice, uint32_t invoice) {
    bench_put_overdue(slice, invoice);
    return &slice->records[invoice - 1u];
}

static void t_stored_days_at_their_limits_raise_nothing(ctest_t *test) {
    money_invoices_slice *slice;
    CHECK(test, watch_bench_open());
    slice = bench_world_invoices();
    overdue_at(slice, 1)->due_day = INT32_MAX;
    overdue_at(slice, 2)->due_day = INT32_MIN;
    overdue_at(slice, 3)->issued_day = INT32_MAX;
    slice->records[2].due_day = 0;
    overdue_at(slice, 4)->seen_utc = INT64_MAX;
    overdue_at(slice, 5)->issued_day = INT32_MIN;
    slice->records[4].due_day = 0;
    CHECK_EQ_I64(test, bench_preset_invoices(), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    overdue_at(slice, 6)->seen_utc = INT64_MIN;
    CHECK_EQ_I64(test, bench_preset_invoices(), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(6));
}

static void t_a_stored_link_it_does_not_know_counts_as_no_link(ctest_t *test) {
    money_invoices_slice *slice;
    CHECK(test, watch_bench_open());
    watch_bench_put_request(1, ODD_STATUS);
    CHECK_EQ_I64(test, watch_bench_preset_bank(), EVTEST_OK);
    slice = bench_world_invoices();
    overdue_at(slice, 1)->paid_by = INVOICES_PAID_BY_REQUEST;
    slice->records[0].paid_ref = 1;
    overdue_at(slice, 2)->paid_by = INVOICES_PAID_BY_LEDGER;
    slice->records[1].paid_ref = UINT32_MAX;
    overdue_at(slice, 3)->paid_by = ODD_STATUS;
    CHECK_EQ_I64(test, bench_preset_invoices(), EVTEST_OK);
    for (uint32_t invoice = 1; invoice <= 3; invoice++) {
        CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
        CHECK(test, bench_raised_about(invoice));
        CHECK(test, bench_open_raised());
    }
}

static void t_a_stored_count_past_the_cap_still_finds_the_link(ctest_t *test) {
    money_invoices_slice *slice;
    CHECK(test, watch_bench_open());
    watch_bench_put_request(1, MONEY_BANK_REQUESTED);
    watch_bench_world_bank()->n_requests = UINT32_MAX;
    bench_put_entry(1, false);
    bench_world_ledger()->n_entries = UINT32_MAX;
    CHECK_EQ_I64(test, watch_bench_preset_bank(), EVTEST_OK);
    CHECK_EQ_I64(test, bench_preset_ledger(), EVTEST_OK);
    slice = bench_world_invoices();
    overdue_at(slice, 1)->paid_by = INVOICES_PAID_BY_REQUEST;
    slice->records[0].paid_ref = 1;
    overdue_at(slice, 2)->paid_by = INVOICES_PAID_BY_LEDGER;
    slice->records[1].paid_ref = 1;
    CHECK_EQ_I64(test, bench_preset_invoices(), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
}

static void t_amount_on_a_stored_gross_at_the_limits_is_the_shared_figure(ctest_t *test) {
    money_invoices_slice *slice;
    notify_raise raise;
    core_str_t title;
    CHECK(test, watch_bench_open());
    slice = bench_world_invoices();
    overdue_at(slice, 1)->gross_cents = INT32_MIN;
    slice->records[0].currency = MONEY_INVOICES_CURRENCY_BGN;
    overdue_at(slice, 2)->gross_cents = INT32_MAX;
    slice->records[1].currency = UINT16_MAX;
    CHECK_EQ_I64(test, bench_preset_invoices(), EVTEST_OK);
    for (uint32_t invoice = 1; invoice <= 2; invoice++) {
        CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
        CHECK(test, watch_bench_raised(&raise, &title));
        CHECK(test, bench_raised_about(invoice));
        CHECK_EQ_I64(test, raise.amount_cents, money_invoices_gross_cents(watch_bench_invoices(), invoice));
        CHECK(test, bench_open_raised());
    }
}

CTEST_SUITE("watch_limits",
            {"stored_days_at_their_limits_raise_nothing", t_stored_days_at_their_limits_raise_nothing},
            {"a_stored_link_it_does_not_know_counts_as_no_link", t_a_stored_link_it_does_not_know_counts_as_no_link},
            {"a_stored_count_past_the_cap_still_finds_the_link",
             t_a_stored_count_past_the_cap_still_finds_the_link},
            {"amount_on_a_stored_gross_at_the_limits_is_the_shared_figure",
             t_amount_on_a_stored_gross_at_the_limits_is_the_shared_figure})
