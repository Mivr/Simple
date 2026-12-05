#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/monthcheck.h"

enum { SECONDS_A_DAY = 86400, NOON_S = 43200 };

static money_invoices_slice slice;

static const int32_t days[] = {0, -5, 10957, 20400, 20431, 47481, 47482, 90000};

static int32_t day_of(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

static uint32_t invoice(int32_t tax_day, int32_t issued_day, int32_t found_day) {
    money_invoices_record *record;
    memset(&slice, 0, sizeof slice);
    record = &slice.records[0];
    record->tax_day = tax_day;
    record->issued_day = issued_day;
    record->seen_utc = (int64_t)found_day * SECONDS_A_DAY + NOON_S;
    slice.n_records = 1;
    return 1;
}

static void t_the_tax_day_sets_the_month_in_both_rules(ctest_t *test) {
    uint32_t held = invoice(day_of("2026-10-28"), day_of("2026-11-02"), day_of("2026-11-05"));
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month(&slice, held), (uint64_t)day_of("2026-10-01"));
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month_issued(&slice, held), (uint64_t)day_of("2026-10-01"));
}

static void t_the_issued_day_sets_the_month_without_a_tax_day(ctest_t *test) {
    uint32_t held = invoice(0, day_of("2026-11-02"), day_of("2026-12-05"));
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month(&slice, held), (uint64_t)day_of("2026-11-01"));
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month_issued(&slice, held), (uint64_t)day_of("2026-11-01"));
}

static void t_the_found_day_serves_only_the_stored_figures_rule(ctest_t *test) {
    uint32_t held = invoice(0, 0, day_of("2026-12-05"));
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month(&slice, held), (uint64_t)day_of("2026-12-01"));
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month_issued(&slice, held), 0);
}

static void t_an_invoice_with_no_day_at_all_is_in_no_month(ctest_t *test) {
    uint32_t held = invoice(0, 0, 0);
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month(&slice, held), 0);
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month_issued(&slice, held), 0);
}

static void t_an_unknown_invoice_is_in_no_month(ctest_t *test) {
    invoice(day_of("2026-10-28"), 0, 0);
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month(&slice, 2), 0);
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month_issued(&slice, 2), 0);
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month(&slice, 0), 0);
    CHECK_EQ_U64(test, (uint64_t)monthcheck_invoice_month_issued(&slice, 0), 0);
}

static bool differs_only_without_both_days(int32_t tax_day, int32_t issued_day, int32_t found_day) {
    uint32_t held = invoice(tax_day, issued_day, found_day);
    bool differ = monthcheck_invoice_month(&slice, held) != monthcheck_invoice_month_issued(&slice, held);
    bool found = eutime_month_first(found_day) != 0;
    bool expected = tax_day == 0 && issued_day == 0 && found;
    return differ == expected;
}

static void t_the_two_month_rules_differ_only_without_tax_and_issued_day(ctest_t *test) {
    size_t count = sizeof days / sizeof days[0];
    for (size_t tax = 0; tax < count; tax++) {
        for (size_t issued = 0; issued < count; issued++) {
            for (size_t found = 0; found < count; found++) {
                CHECK(test, differs_only_without_both_days(days[tax], days[issued], days[found]));
            }
        }
    }
}

static void t_the_issued_rule_never_gives_a_month_outside_2000_to_2099(ctest_t *test) {
    size_t count = sizeof days / sizeof days[0];
    for (size_t tax = 0; tax < count; tax++) {
        uint32_t held = invoice(days[tax], days[(tax + 3u) % count], 0);
        int32_t month = monthcheck_invoice_month_issued(&slice, held);
        CHECK(test, month == 0 || (month >= 10957 && month <= 47481));
    }
}

static uint32_t counted_case(uint8_t state, uint8_t kind, int32_t tax_day, int32_t issued_day) {
    uint32_t held = invoice(tax_day, issued_day, 0);
    slice.records[0].reader_state = state;
    slice.records[0].kind = kind;
    return held;
}

static void t_a_read_invoice_is_counted_in_the_month_of_its_tax_day(ctest_t *test) {
    uint32_t held = counted_case(INVOICES_READ, INVOICES_KIND_INVOICE, day_of("2026-10-28"), day_of("2026-11-02"));
    CHECK(test, monthcheck_invoice_counted(&slice, held, day_of("2026-10-01")));
    CHECK(test, !monthcheck_invoice_counted(&slice, held, day_of("2026-11-01")));
}

static void t_a_read_invoice_without_a_tax_day_is_counted_in_its_issued_month(ctest_t *test) {
    uint32_t held = counted_case(INVOICES_READ, INVOICES_KIND_CREDIT_NOTE, 0, day_of("2026-11-02"));
    CHECK(test, monthcheck_invoice_counted(&slice, held, day_of("2026-11-01")));
    CHECK(test, !monthcheck_invoice_counted(&slice, held, day_of("2026-12-01")));
}

static void t_an_invoice_that_is_not_read_is_not_counted(ctest_t *test) {
    uint8_t states[] = {INVOICES_NEW, INVOICES_UNREADABLE, INVOICES_NOT_INVOICE, INVOICES_SKIPPED};
    for (size_t place = 0; place < sizeof states; place++) {
        uint32_t held = counted_case(states[place], INVOICES_KIND_INVOICE, 0, day_of("2026-11-02"));
        CHECK(test, !monthcheck_invoice_counted(&slice, held, day_of("2026-11-01")));
    }
}

static void t_a_proforma_is_not_counted_and_the_other_kinds_are(ctest_t *test) {
    uint8_t kinds[] = {INVOICES_KIND_INVOICE, INVOICES_KIND_CREDIT_NOTE, INVOICES_KIND_DEBIT_NOTE, INVOICES_KIND_PROFORMA};
    for (size_t place = 0; place < sizeof kinds; place++) {
        uint32_t held = counted_case(INVOICES_READ, kinds[place], 0, day_of("2026-11-02"));
        CHECK_EQ_U64(test, monthcheck_invoice_counted(&slice, held, day_of("2026-11-01")), kinds[place] != INVOICES_KIND_PROFORMA);
    }
}

static void t_an_invoice_without_days_or_unknown_is_counted_in_no_real_month(ctest_t *test) {
    uint32_t held = counted_case(INVOICES_READ, INVOICES_KIND_INVOICE, 0, 0);
    CHECK(test, !monthcheck_invoice_counted(&slice, held, day_of("2026-11-01")));
    CHECK(test, !monthcheck_invoice_counted(&slice, 2, day_of("2026-11-01")));
    CHECK(test, !monthcheck_invoice_counted(&slice, 0, day_of("2026-11-01")));
}

CTEST_SUITE("monthcheck_invoice_month", {"the_tax_day_sets_the_month_in_both_rules", t_the_tax_day_sets_the_month_in_both_rules},
            {"the_issued_day_sets_the_month_without_a_tax_day", t_the_issued_day_sets_the_month_without_a_tax_day},
            {"the_found_day_serves_only_the_stored_figures_rule", t_the_found_day_serves_only_the_stored_figures_rule},
            {"an_invoice_with_no_day_at_all_is_in_no_month", t_an_invoice_with_no_day_at_all_is_in_no_month},
            {"an_unknown_invoice_is_in_no_month", t_an_unknown_invoice_is_in_no_month},
            {"the_two_month_rules_differ_only_without_tax_and_issued_day",
             t_the_two_month_rules_differ_only_without_tax_and_issued_day},
            {"the_issued_rule_never_gives_a_month_outside_2000_to_2099",
             t_the_issued_rule_never_gives_a_month_outside_2000_to_2099},
            {"a_read_invoice_is_counted_in_the_month_of_its_tax_day", t_a_read_invoice_is_counted_in_the_month_of_its_tax_day},
            {"a_read_invoice_without_a_tax_day_is_counted_in_its_issued_month",
             t_a_read_invoice_without_a_tax_day_is_counted_in_its_issued_month},
            {"an_invoice_that_is_not_read_is_not_counted", t_an_invoice_that_is_not_read_is_not_counted},
            {"a_proforma_is_not_counted_and_the_other_kinds_are", t_a_proforma_is_not_counted_and_the_other_kinds_are},
            {"an_invoice_without_days_or_unknown_is_counted_in_no_real_month",
             t_an_invoice_without_days_or_unknown_is_counted_in_no_real_month})

