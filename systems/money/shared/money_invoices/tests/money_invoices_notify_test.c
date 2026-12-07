#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

enum { SECOND_FOUND_AGO_S = 40 * BENCH_DAY_S };

static bool notify_on(uint32_t invoice, int32_t today) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_UNKNOWN, .entry_live = 0};
    return money_invoices_should_notify(bench_slice(), invoice, today, &link);
}

static bool notify_linked(uint32_t invoice, int32_t today, uint8_t status) {
    money_invoices_link link = {.request_status = status, .entry_live = 0};
    return money_invoices_should_notify(bench_slice(), invoice, today, &link);
}

static evtest_rc correct_kind(uint32_t invoice, uint8_t kind) {
    invoices_corrected correction = bench_correction(invoice, bench_bit(MONEY_INVOICES_FIELD_KIND));
    bench_words none = bench_words_none();
    correction.kind = kind;
    return bench_correct(&correction, &none);
}

static void t_a_printed_due_day_itself_is_not_overdue(ctest_t *test) {
    int32_t due = bench_found_day() + 3;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_found_day() - 10, due), 1);
    CHECK(test, !notify_on(1, due));
    CHECK(test, notify_on(1, due + 1));
}

static void t_without_a_due_day_it_is_overdue_after_fourteen_days(ctest_t *test) {
    int32_t issued = bench_found_day() - 2;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, issued, 0), 1);
    CHECK(test, !notify_on(1, issued + 14));
    CHECK(test, notify_on(1, issued + 15));
}

static void t_due_on_the_day_its_own_file_arrived_is_notified(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_found_day() - 10, bench_found_day()), 1);
    CHECK(test, notify_on(1, bench_found_day() + 1));
    CHECK_EQ_U64(test, bench_invoice(2, bench_found_day() - 14, 0), 2);
    CHECK(test, notify_on(2, bench_found_day() + 1));
}

static void t_due_the_day_before_its_own_file_arrived_is_never_notified(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 9), EVTEST_OK);
    CHECK_EQ_U64(test, bench_invoice(2, bench_found_day() - 10, bench_found_day() - 1), 2);
    CHECK_EQ_U64(test, bench_invoice(3, bench_found_day() - 16, 0), 3);
    for (int32_t today = bench_found_day() - 1; today <= bench_found_day() + 70; today++) {
        CHECK(test, !notify_on(2, today));
        CHECK(test, !notify_on(3, today));
    }
}

static void t_sixty_days_past_due_is_the_last_day(ctest_t *test) {
    int32_t due = bench_found_day() + 1;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_found_day(), due), 1);
    CHECK(test, notify_on(1, due + 60));
    CHECK(test, !notify_on(1, due + 61));
}

static void t_a_requested_payment_is_not_notified_and_a_cancelled_one_is(ctest_t *test) {
    int32_t due = bench_found_day() + 1;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_found_day(), due), 1);
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_BY_REQUEST, 1, NULL), EVTEST_OK);
    CHECK(test, !notify_linked(1, due + 1, MONEY_INVOICES_REQUEST_REQUESTED));
    CHECK(test, !notify_linked(1, due + 1, MONEY_INVOICES_REQUEST_PAID));
    CHECK(test, notify_linked(1, due + 1, MONEY_INVOICES_REQUEST_CANCELLED));
    CHECK(test, notify_linked(1, due + 1, MONEY_INVOICES_REQUEST_UNKNOWN));
}

static void t_only_read_invoices_and_debit_notes_are_notified(ctest_t *test) {
    int32_t due = bench_found_day() + 1;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_found_day(), due), 1);
    CHECK_EQ_I64(test, bench_add_file(2, 2), EVTEST_OK);
    CHECK_EQ_I64(test, correct_kind(1, INVOICES_KIND_DEBIT_NOTE), EVTEST_OK);
    CHECK(test, notify_on(1, due + 1));
    CHECK_EQ_I64(test, correct_kind(1, INVOICES_KIND_PROFORMA), EVTEST_OK);
    CHECK(test, !notify_on(1, due + 1));
    CHECK_EQ_I64(test, correct_kind(1, INVOICES_KIND_CREDIT_NOTE), EVTEST_OK);
    CHECK(test, !notify_on(1, due + 1));
    CHECK(test, !notify_on(2, due + 1));
    CHECK(test, !notify_on(3, due + 1));
}

static void t_a_file_found_at_another_time_is_judged_by_its_own_day(ctest_t *test) {
    int32_t earlier = bench_found_day() - 20;
    CHECK(test, money_invoices_bench_open());
    money_invoices_bench_time(BENCH_NOW_S - SECOND_FOUND_AGO_S);
    CHECK_EQ_U64(test, bench_invoice(1, earlier - 5, earlier + 2), 1);
    CHECK_EQ_I64(test, money_invoices_found_day(bench_slice(), 1), earlier);
    CHECK(test, notify_on(1, earlier + 3));
    CHECK(test, !notify_on(1, earlier + 63));
}

CTEST_SUITE("money_invoices_notify",
    {"a_printed_due_day_itself_is_not_overdue", t_a_printed_due_day_itself_is_not_overdue},
    {"without_a_due_day_it_is_overdue_after_fourteen_days", t_without_a_due_day_it_is_overdue_after_fourteen_days},
    {"due_on_the_day_its_own_file_arrived_is_notified", t_due_on_the_day_its_own_file_arrived_is_notified},
    {"due_the_day_before_its_own_file_arrived_is_never_notified",
     t_due_the_day_before_its_own_file_arrived_is_never_notified},
    {"sixty_days_past_due_is_the_last_day", t_sixty_days_past_due_is_the_last_day},
    {"a_requested_payment_is_not_notified_and_a_cancelled_one_is",
     t_a_requested_payment_is_not_notified_and_a_cancelled_one_is},
    {"only_read_invoices_and_debit_notes_are_notified", t_only_read_invoices_and_debit_notes_are_notified},
    {"a_file_found_at_another_time_is_judged_by_its_own_day", t_a_file_found_at_another_time_is_judged_by_its_own_day})
