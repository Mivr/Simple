#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthcheck/tests/mcfx.h"

static mcfx_world_t g_world;
static monthcheck_t g_check;

static const int64_t k_zero[FISCAL_AMOUNTS] = {0, 0, 0, 0, 0};

static const monthcheck_item_t *fiscal_item(void) {
    return &g_check.items[MONTHEND_ITEM_FISCAL - 1u];
}

static const monthcheck_item_t *shifts_item(void) {
    return &g_check.items[MONTHEND_ITEM_SHIFTS - 1u];
}

static bool check_on(const char *today) {
    return mcfx_check(&g_world, "2026-11-01", today, &g_check);
}

static bool waive(uint8_t item, uint8_t subject, uint8_t report) {
    return mcfx_mark(&g_world, "2026-11-01", item, MONTHEND_WAIVE, subject, report, mcfx_utc("2026-12-05", MCFX_NOON));
}

static bool door_till(void) {
    return mcfx_device(&g_world, SALES_REG_DOOR, FISCAL_MIRROR_POS, "2026-01-01") == 2;
}

static void t_a_missing_report_names_the_device_kind_and_source(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world) && door_till());
    CHECK(test, mcfx_report(&g_world, 2, FISCAL_REPORT_PAYMENTS, FISCAL_SOURCE_PRINTED, "2026-11-01", k_zero, 21));
    CHECK(test, check_on("2026-12-07"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_REPORT_MISSING);
    CHECK_EQ_U64(test, fiscal_item()->subject, 2);
    CHECK_EQ_U64(test, fiscal_item()->count, FISCAL_REPORT_VAT * 4 + FISCAL_SOURCE_PRINTED);
    CHECK_EQ_U64(test, g_check.ready, 0);
    CHECK(test, mcfx_report(&g_world, 2, FISCAL_REPORT_VAT, FISCAL_SOURCE_PRINTED, "2026-11-01", k_zero, 22));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_DONE);
}

static void t_a_printed_report_without_a_scan(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world) && door_till());
    CHECK(test, mcfx_report(&g_world, 2, FISCAL_REPORT_PAYMENTS, FISCAL_SOURCE_PRINTED, "2026-11-01", k_zero, 0));
    CHECK(test, mcfx_report(&g_world, 2, FISCAL_REPORT_VAT, FISCAL_SOURCE_PRINTED, "2026-11-01", k_zero, 22));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_REPORT_NO_FILE);
    CHECK_EQ_U64(test, fiscal_item()->subject, 2);
    CHECK_EQ_U64(test, fiscal_item()->count, FISCAL_REPORT_PAYMENTS);
}

static void t_group_vat_that_does_not_add_up(ctest_t *test) {
    const int64_t vat[FISCAL_AMOUNTS] = {0, 30000, 0, 0, 4000};
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_report(&g_world, 1, FISCAL_REPORT_VAT, FISCAL_SOURCE_PRINTED, "2026-11-01", vat, 12));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_VAT_NOT_ADDING_UP);
    CHECK_EQ_U64(test, fiscal_item()->subject, 1);
}

static void t_reports_that_differ_from_the_receipts(ctest_t *test) {
    const int64_t payments[FISCAL_AMOUNTS] = {12500, 20000, 0, 32500, 0};
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_report(&g_world, 1, FISCAL_REPORT_PAYMENTS, FISCAL_SOURCE_PRINTED, "2026-11-01", payments, 11));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_RECEIPTS_DIFFER);
    CHECK_EQ_U64(test, fiscal_item()->subject, SALES_REG_BAR);
    CHECK_EQ_I64(test, fiscal_item()->amount_cents, 2500);
}

static void t_a_device_waiver_and_a_report_kind_waiver(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world) && door_till());
    CHECK(test, waive(MONTHEND_ITEM_FISCAL, 2, MONTHEND_REPORT_BOTH));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, g_check.ready, 1);
    CHECK(test, mcfx_clean_month(&g_world) && door_till());
    CHECK(test, mcfx_report(&g_world, 2, FISCAL_REPORT_VAT, FISCAL_SOURCE_PRINTED, "2026-11-01", k_zero, 22));
    CHECK(test, waive(MONTHEND_ITEM_FISCAL, 2, MONTHEND_REPORT_VAT));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_REPORT_MISSING);
    CHECK_EQ_U64(test, fiscal_item()->count, FISCAL_REPORT_PAYMENTS * 4 + FISCAL_SOURCE_PRINTED);
    CHECK(test, waive(MONTHEND_ITEM_FISCAL, 2, MONTHEND_REPORT_PAYMENTS));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_WAIVED);
    CHECK(test, mcfx_clean_month(&g_world) && door_till());
    CHECK(test, waive(MONTHEND_ITEM_FISCAL, 0, MONTHEND_REPORT_BOTH));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_WAIVED);
}

static bool z_sums(uint8_t device, const char *month, uint32_t first_z, uint32_t last_z) {
    fiscal_report_t report;
    uint8_t kind;
    for (kind = FISCAL_REPORT_PAYMENTS; kind <= FISCAL_REPORT_VAT; kind++) {
        memset(&report, 0, sizeof report);
        report.device = device;
        report.kind = kind;
        report.currency = MCFX_EUR;
        report.month_day = mcfx_day(month);
        report.first_z = first_z;
        report.last_z = last_z;
        report.source = FISCAL_SOURCE_ZSUM;
        report.z_count = (uint8_t)(last_z - first_z + 1u);
        if (kind == FISCAL_REPORT_VAT) report.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
        if (!mcfx_apply(&g_world, MCFX_TO_FISCAL, FISCAL_REPORT_SET, &report, sizeof report)) return false;
    }
    return g_world.fiscal.n_rejected == 0;
}

static bool journal_device(void) {
    return mcfx_clean_month(&g_world) && mcfx_device(&g_world, SALES_REG_DOOR, FISCAL_MIRROR_NONE, "2026-01-01") == 2 &&
           z_sums(2, "2026-10-01", 71, 100);
}

static void t_a_journal_device_is_checked_by_its_z_sums(ctest_t *test) {
    CHECK(test, journal_device());
    CHECK(test, z_sums(2, "2026-11-01", 101, 130));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_DONE);
    CHECK(test, journal_device());
    CHECK(test, z_sums(2, "2026-11-01", 105, 130));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_Z_GAP);
    CHECK_EQ_U64(test, fiscal_item()->subject, 2);
    CHECK_EQ_U64(test, fiscal_item()->count, 100);
    CHECK(test, journal_device());
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_REPORT_MISSING);
    CHECK_EQ_U64(test, fiscal_item()->count, FISCAL_REPORT_PAYMENTS * 4 + FISCAL_SOURCE_ZSUM);
}

static void t_a_printed_report_that_differs_from_the_z_sum(ctest_t *test) {
    const int64_t printed[FISCAL_AMOUNTS] = {300, 0, 0, 300, 0};
    CHECK(test, journal_device());
    CHECK(test, z_sums(2, "2026-11-01", 101, 130));
    CHECK(test, mcfx_report(&g_world, 2, FISCAL_REPORT_PAYMENTS, FISCAL_SOURCE_PRINTED, "2026-11-01", printed, 23));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_PRINTED_DIFFERS);
    CHECK_EQ_I64(test, fiscal_item()->amount_cents, 300);
}

static void t_nights_of_a_journal_device_keep_shifts_open_until_waived(ctest_t *test) {
    CHECK(test, journal_device());
    CHECK(test, z_sums(2, "2026-11-01", 101, 130));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, shifts_item()->code, MONTHCHECK_CODE_UNSEEN_NIGHTS);
    CHECK_EQ_U64(test, shifts_item()->subject, 2);
    CHECK_EQ_U64(test, g_check.ready, 0);
    CHECK(test, waive(MONTHEND_ITEM_SHIFTS, 0, MONTHEND_REPORT_BOTH));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, g_check.ready, 1);
}

static void t_a_device_retired_before_the_month_is_not_asked(ctest_t *test) {
    fiscal_device_t device;
    CHECK(test, mcfx_clean_month(&g_world) && door_till());
    device = g_world.fiscal.devices[1];
    device.to_day = mcfx_day("2026-10-31");
    CHECK(test, mcfx_apply(&g_world, MCFX_TO_FISCAL, FISCAL_DEVICE_SET, &device, sizeof device));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_DONE);
}

CTEST_SUITE("monthcheck_fiscal",
            {"a_missing_report_names_the_device_kind_and_source", t_a_missing_report_names_the_device_kind_and_source},
            {"a_printed_report_without_a_scan", t_a_printed_report_without_a_scan},
            {"group_vat_that_does_not_add_up", t_group_vat_that_does_not_add_up},
            {"reports_that_differ_from_the_receipts", t_reports_that_differ_from_the_receipts},
            {"a_device_waiver_and_a_report_kind_waiver", t_a_device_waiver_and_a_report_kind_waiver},
            {"a_journal_device_is_checked_by_its_z_sums", t_a_journal_device_is_checked_by_its_z_sums},
            {"a_printed_report_that_differs_from_the_z_sum", t_a_printed_report_that_differs_from_the_z_sum},
            {"nights_of_a_journal_device_keep_shifts_open_until_waived",
             t_nights_of_a_journal_device_keep_shifts_open_until_waived},
            {"a_device_retired_before_the_month_is_not_asked", t_a_device_retired_before_the_month_is_not_asked})
