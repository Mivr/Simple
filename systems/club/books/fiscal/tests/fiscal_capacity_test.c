#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum { JOURNAL = 1, CURRENCIES = FISCAL_REPORTS_CAP / 4, CASH = 120000 };

static fifx_books_t g_books;
static fiscal_slice_t g_before;

static int32_t november(void) {
    return fifx_month("2026-11");
}

static fiscal_report_t numbered(uint32_t number) {
    uint8_t kind = (uint8_t)(FISCAL_REPORT_PAYMENTS + number % 2u);
    uint8_t source = (uint8_t)(FISCAL_SOURCE_PRINTED + (number / 2u) % 2u);
    fiscal_report_t report = kind == FISCAL_REPORT_PAYMENTS ? fifx_payments(JOURNAL, november(), source, CASH, 0)
                                                            : fifx_vat(JOURNAL, november(), source, 0, CASH);
    report.currency = (uint16_t)(1u + number / 4u);
    return report;
}

static bool fill_reports(void) {
    fiscal_device_t journal = fifx_device("door-1", "XD000201", SALES_REG_DOOR, FISCAL_MIRROR_NONE, november());
    uint32_t number;
    memset(&g_books, 0, sizeof g_books);
    if (!fifx_add_device(&g_books, &journal)) return false;
    for (number = 0; number < FISCAL_REPORTS_CAP; number++) {
        fiscal_report_t report = numbered(number);
        if (!fifx_put_report(&g_books, &report)) return false;
    }
    return g_books.fiscal.n_reports == FISCAL_REPORTS_CAP;
}

static void t_the_slice_holds_one_thousand_and_twenty_four_reports(ctest_t *test) {
    CHECK(test, fill_reports());
    CHECK_EQ_U64(test, g_books.fiscal.reports[0].currency, 1);
    CHECK_EQ_U64(test, g_books.fiscal.reports[FISCAL_REPORTS_CAP - 1].currency, CURRENCIES);
    CHECK(test, fiscal_report(&g_books.fiscal, JOURNAL, FISCAL_REPORT_VAT, november(), CURRENCIES, 2) != NULL);
}

static void t_a_new_report_beyond_capacity_is_refused_as_full(ctest_t *test) {
    fiscal_report_t report = numbered(FISCAL_REPORTS_CAP);
    CHECK(test, fill_reports());
    CHECK_EQ_U64(test, fifx_report_outcome(&g_books, &report), FISCAL_REJECT_FULL);
    CHECK_EQ_U64(test, g_books.fiscal.n_reports, FISCAL_REPORTS_CAP);
    CHECK_EQ_U64(test, g_books.fiscal.n_rejected, 1);
}

static void t_a_held_report_can_still_change_at_capacity(ctest_t *test) {
    fiscal_report_t report = numbered(FISCAL_REPORTS_CAP - 1);
    CHECK(test, fill_reports());
    CHECK_EQ_U64(test, fifx_report_outcome(&g_books, &report), FIFX_NOTHING);
    report.amounts[FISCAL_GROUP_A] = 600;
    CHECK_EQ_U64(test, fifx_report_outcome(&g_books, &report), FIFX_ACCEPTED);
    CHECK_EQ_I64(test, g_books.fiscal.reports[FISCAL_REPORTS_CAP - 1].amounts[FISCAL_GROUP_A], 600);
}

static void t_a_new_report_fact_beyond_capacity_is_counted_not_kept(ctest_t *test) {
    fiscal_report_t report = numbered(FISCAL_REPORTS_CAP);
    ev_t fact = fifx_ev(FISCAL_REPORT_SET, &report, sizeof report);
    CHECK(test, fill_reports());
    memcpy(&g_before, &g_books.fiscal, sizeof g_before);
    fiscal_fold(&g_books.fiscal, &fact);
    CHECK_EQ_U64(test, g_books.fiscal.n_rejected, 1);
    CHECK_EQ_MEM(test, g_books.fiscal.reports, sizeof g_books.fiscal.reports, g_before.reports,
                 sizeof g_before.reports);
}

static bool fill_devices(void) {
    char serial[] = "XQ00000A";
    char label[] = "spare-a";
    unsigned added;
    memset(&g_books, 0, sizeof g_books);
    for (added = 0; added < FISCAL_DEVICES_CAP; added++) {
        fiscal_device_t device;
        serial[7] = (char)('A' + added);
        label[6] = (char)('a' + added);
        device = fifx_device(label, serial, SALES_REG_OTHER, FISCAL_MIRROR_NONE, november());
        if (!fifx_add_device(&g_books, &device)) return false;
    }
    return g_books.fiscal.n_devices == FISCAL_DEVICES_CAP;
}

static void t_a_device_fact_past_the_last_id_is_counted_not_kept(ctest_t *test) {
    fiscal_device_t ninth = fifx_device("spare-i", "XQ00000I", SALES_REG_OTHER, FISCAL_MIRROR_NONE, november());
    fiscal_device_t first;
    ev_t fact;
    CHECK(test, fill_devices());
    CHECK_EQ_U64(test, fifx_device_outcome(&g_books, &ninth), FISCAL_REJECT_FULL);
    ninth.device = FISCAL_DEVICES_CAP + 1;
    fact = fifx_ev(FISCAL_DEVICE_SET, &ninth, sizeof ninth);
    fiscal_fold(&g_books.fiscal, &fact);
    CHECK_EQ_U64(test, g_books.fiscal.n_devices, FISCAL_DEVICES_CAP);
    CHECK_EQ_U64(test, g_books.fiscal.n_rejected, 2);
    first = *fiscal_device(&g_books.fiscal, 1);
    first.to_day = november() + 20;
    CHECK_EQ_U64(test, fifx_device_outcome(&g_books, &first), FIFX_ACCEPTED);
}

CTEST_SUITE("fiscal_capacity",
    {"the_slice_holds_one_thousand_and_twenty_four_reports", t_the_slice_holds_one_thousand_and_twenty_four_reports},
    {"a_new_report_beyond_capacity_is_refused_as_full", t_a_new_report_beyond_capacity_is_refused_as_full},
    {"a_held_report_can_still_change_at_capacity", t_a_held_report_can_still_change_at_capacity},
    {"a_new_report_fact_beyond_capacity_is_counted_not_kept", t_a_new_report_fact_beyond_capacity_is_counted_not_kept},
    {"a_device_fact_past_the_last_id_is_counted_not_kept", t_a_device_fact_past_the_last_id_is_counted_not_kept})
