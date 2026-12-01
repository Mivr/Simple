#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum { REPORTS = 6, CASH = 98000 };

static fiscal_slice_t g_slice;
static fiscal_slice_t g_other;
static fiscal_slice_t g_once;

static int32_t november(void) {
    return fifx_month("2026-11");
}

static ev_t device_fact(uint8_t id, const char *label, const char *serial, uint8_t mirror) {
    fiscal_device_t device = fifx_device(label, serial, SALES_REG_BAR, mirror, fifx_month("2026-01"));
    device.device = id;
    return fifx_ev(FISCAL_DEVICE_SET, &device, sizeof device);
}

static void fold_devices(fiscal_slice_t *slice) {
    ev_t till = device_fact(1, "bar-1", "XB000101", FISCAL_MIRROR_POS);
    ev_t journal = device_fact(2, "bar-j", "XJ000301", FISCAL_MIRROR_NONE);
    memset(slice, 0, sizeof *slice);
    fiscal_fold(slice, &till);
    fiscal_fold(slice, &journal);
}

static ev_t report_fact(unsigned number) {
    int32_t month = number % 2u == 0 ? november() : fifx_month("2026-10");
    fiscal_report_t report = number < 4u ? fifx_payments((uint8_t)(1u + number / 2u), month, FISCAL_SOURCE_PRINTED,
                                                         CASH, 0)
                                         : fifx_vat(2, month, FISCAL_SOURCE_ZSUM, 0, CASH);
    return fifx_ev(FISCAL_REPORT_SET, &report, sizeof report);
}

static void t_the_same_facts_folded_twice_give_the_same_bytes(ctest_t *test) {
    unsigned number;
    fold_devices(&g_slice);
    for (number = 0; number < REPORTS; number++) {
        ev_t fact = report_fact(number);
        fiscal_fold(&g_slice, &fact);
    }
    memcpy(&g_once, &g_slice, sizeof g_once);
    memcpy(&g_other, &g_slice, sizeof g_other);
    for (number = 0; number < REPORTS; number++) {
        ev_t fact = report_fact(number);
        fiscal_fold(&g_other, &fact);
    }
    {
        ev_t till = device_fact(1, "bar-1", "XB000101", FISCAL_MIRROR_POS);
        fiscal_fold(&g_other, &till);
    }
    CHECK_EQ_MEM(test, &g_other, sizeof g_other, &g_once, sizeof g_once);
    CHECK_EQ_U64(test, g_once.n_reports, REPORTS);
    CHECK_EQ_U64(test, g_once.n_rejected, 0);
}

static void t_reports_folded_in_any_order_are_kept_in_key_order(ctest_t *test) {
    unsigned number;
    fold_devices(&g_slice);
    fold_devices(&g_other);
    for (number = 0; number < REPORTS; number++) {
        ev_t forward = report_fact(number);
        ev_t backward = report_fact(REPORTS - 1u - number);
        fiscal_fold(&g_slice, &forward);
        fiscal_fold(&g_other, &backward);
    }
    CHECK_EQ_MEM(test, &g_slice, sizeof g_slice, &g_other, sizeof g_other);
    CHECK_EQ_I64(test, g_slice.reports[0].month_day, fifx_month("2026-10"));
    CHECK_EQ_I64(test, g_slice.reports[REPORTS - 1].month_day, november());
}

static void t_a_device_fact_replaces_its_record(ctest_t *test) {
    ev_t renamed = device_fact(1, "bar-main", "XB000101", FISCAL_MIRROR_POS);
    fold_devices(&g_slice);
    fiscal_fold(&g_slice, &renamed);
    CHECK_EQ_U64(test, g_slice.n_devices, 2);
    CHECK_EQ_U64(test, fiscal_device(&g_slice, 1)->label_len, 8);
}

static void fold_device(uint8_t id, const char *label, const char *serial) {
    ev_t fact = device_fact(id, label, serial, FISCAL_MIRROR_POS);
    fiscal_fold(&g_slice, &fact);
}

static void fold_payments(uint8_t device, int32_t month_day) {
    fiscal_report_t report = fifx_payments(device, month_day, FISCAL_SOURCE_PRINTED, CASH, 0);
    ev_t fact = fifx_ev(FISCAL_REPORT_SET, &report, sizeof report);
    fiscal_fold(&g_slice, &fact);
}

static void t_unsound_facts_are_counted_and_change_nothing_else(ctest_t *test) {
    fold_devices(&g_slice);
    memcpy(&g_other, &g_slice, sizeof g_other);
    fold_device(4, "bar-4", "XB000104");
    fold_device(3, "Bar", "XB000103");
    fold_payments(3, november());
    fold_payments(1, november() + 2);
    CHECK_EQ_U64(test, g_slice.n_rejected, 4);
    g_slice.n_rejected = 0;
    CHECK_EQ_MEM(test, &g_slice, sizeof g_slice, &g_other, sizeof g_other);
}

static void t_a_rejection_fact_is_counted(ctest_t *test) {
    fiscal_rejected_t rejected;
    ev_t fact, foreign;
    memset(&rejected, 0, sizeof rejected);
    rejected.reason = FISCAL_REJECT_UNKNOWN;
    fact = fifx_ev(FISCAL_REJECTED, &rejected, sizeof rejected);
    foreign = fifx_ev(MONTHEND_REJECTED, &rejected, sizeof rejected);
    memset(&g_slice, 0, sizeof g_slice);
    fiscal_fold(&g_slice, &fact);
    fiscal_fold(&g_slice, &fact);
    fiscal_fold(&g_slice, &foreign);
    CHECK_EQ_U64(test, g_slice.n_rejected, 2);
}

CTEST_SUITE("fiscal_fold",
    {"the_same_facts_folded_twice_give_the_same_bytes", t_the_same_facts_folded_twice_give_the_same_bytes},
    {"reports_folded_in_any_order_are_kept_in_key_order", t_reports_folded_in_any_order_are_kept_in_key_order},
    {"a_device_fact_replaces_its_record", t_a_device_fact_replaces_its_record},
    {"unsound_facts_are_counted_and_change_nothing_else", t_unsound_facts_are_counted_and_change_nothing_else},
    {"a_rejection_fact_is_counted", t_a_rejection_fact_is_counted})
