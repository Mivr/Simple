#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static monthcheck_list list;

static const int64_t zero[BOOKS_AMOUNTS] = {0, 0, 0, 0, 0};

static const monthcheck_item *fiscal_item(void) {
    return &list.items[BOOKS_ITEM_FISCAL - 1u];
}

static const monthcheck_item *shifts_item(void) {
    return &list.items[BOOKS_ITEM_SHIFTS - 1u];
}

static bool check_on(const char *today) {
    return world_check("2026-11-01", today, &list);
}

static bool waive(uint8_t item, uint8_t subject, uint8_t report) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = item, .action = BOOKS_MARK_WAIVE,
                                         .subject = subject, .report = report,
                                         .decided_s = world_utc("2026-12-05", WORLD_NOON)});
}

static bool door_till(void) {
    return world_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_POS, "2026-01-01") == 2;
}

static bool printed(uint8_t device, uint8_t kind, const int64_t *amounts, uint32_t file) {
    return world_report(&(world_report_spec){.device = device, .kind = kind, .source = BOOKS_REPORT_PRINTED,
                                             .month = "2026-11-01", .amounts = amounts, .file = file});
}

static void t_a_missing_report_names_the_device_kind_and_source(ctest_t *test) {
    CHECK(test, world_clean_month() && door_till());
    CHECK(test, printed(2, BOOKS_REPORT_PAYMENTS, zero, 21));
    CHECK(test, check_on("2026-12-07"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_REPORT_MISSING);
    CHECK_EQ_U64(test, fiscal_item()->subject, 2);
    CHECK_EQ_U64(test, fiscal_item()->count, BOOKS_REPORT_VAT * 4 + BOOKS_REPORT_PRINTED);
    CHECK_EQ_U64(test, list.ready, 0);
    CHECK(test, printed(2, BOOKS_REPORT_VAT, zero, 22));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_DONE);
}

static void t_a_printed_report_without_a_scan(ctest_t *test) {
    CHECK(test, world_clean_month() && door_till());
    CHECK(test, printed(2, BOOKS_REPORT_PAYMENTS, zero, 0));
    CHECK(test, printed(2, BOOKS_REPORT_VAT, zero, 22));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_REPORT_NO_FILE);
    CHECK_EQ_U64(test, fiscal_item()->subject, 2);
    CHECK_EQ_U64(test, fiscal_item()->count, BOOKS_REPORT_PAYMENTS);
}

static void t_group_vat_that_does_not_add_up(ctest_t *test) {
    const int64_t vat[BOOKS_AMOUNTS] = {0, 30000, 0, 0, 4000};
    CHECK(test, world_clean_month());
    CHECK(test, printed(1, BOOKS_REPORT_VAT, vat, 12));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_VAT_NOT_ADDING_UP);
    CHECK_EQ_U64(test, fiscal_item()->subject, 1);
}

static void t_reports_that_differ_from_the_receipts(ctest_t *test) {
    const int64_t payments[BOOKS_AMOUNTS] = {12500, 20000, 0, 32500, 0};
    CHECK(test, world_clean_month());
    CHECK(test, printed(1, BOOKS_REPORT_PAYMENTS, payments, 11));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_RECEIPTS_DIFFER);
    CHECK_EQ_U64(test, fiscal_item()->subject, BOOKS_REGISTER_BAR);
    CHECK_EQ_I64(test, fiscal_item()->amount_cents, 2500);
}

static void t_a_device_waiver_waives_both_report_kinds(ctest_t *test) {
    CHECK(test, world_clean_month() && door_till());
    CHECK(test, waive(BOOKS_ITEM_FISCAL, 2, BOOKS_REPORT_BOTH));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, list.ready, 1);
}

static void t_a_report_kind_waiver_waives_only_that_kind(ctest_t *test) {
    CHECK(test, world_clean_month() && door_till());
    CHECK(test, printed(2, BOOKS_REPORT_VAT, zero, 22));
    CHECK(test, waive(BOOKS_ITEM_FISCAL, 2, BOOKS_REPORT_VAT));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->code, MONTHCHECK_CODE_REPORT_MISSING);
    CHECK_EQ_U64(test, fiscal_item()->count, BOOKS_REPORT_PAYMENTS * 4 + BOOKS_REPORT_PRINTED);
    CHECK(test, waive(BOOKS_ITEM_FISCAL, 2, BOOKS_REPORT_PAYMENTS));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_WAIVED);
}

static void t_a_waiver_for_every_device_waives_the_item(ctest_t *test) {
    CHECK(test, world_clean_month() && door_till());
    CHECK(test, waive(BOOKS_ITEM_FISCAL, 0, BOOKS_REPORT_BOTH));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_WAIVED);
}

static bool z_sums(uint8_t device, const char *month, uint32_t first_z, uint32_t last_z) {
    books_fiscal_report_set report;
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        memset(&report, 0, sizeof report);
        report.device = device;
        report.kind = kind;
        report.currency = FISCAL_EURO;
        report.month_day = world_day(month);
        report.first_z = first_z;
        report.last_z = last_z;
        report.source = BOOKS_REPORT_ZSUM;
        report.z_count = (uint8_t)(last_z - first_z + 1u);
        if (kind == BOOKS_REPORT_VAT) report.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
        if (!world_fold(WORLD_TO_FISCAL, BOOKS_FISCAL_REPORT_SET, &report, sizeof report)) return false;
    }
    return world_now()->fiscal.book.n_rejected == 0;
}

static bool journal_device(void) {
    return world_clean_month() && world_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, "2026-01-01") == 2 &&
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
    CHECK_EQ_U64(test, fiscal_item()->count, BOOKS_REPORT_PAYMENTS * 4 + BOOKS_REPORT_ZSUM);
}

static void t_a_printed_report_that_differs_from_the_z_sum(ctest_t *test) {
    const int64_t amounts[BOOKS_AMOUNTS] = {300, 0, 0, 300, 0};
    CHECK(test, journal_device());
    CHECK(test, z_sums(2, "2026-11-01", 101, 130));
    CHECK(test, printed(2, BOOKS_REPORT_PAYMENTS, amounts, 23));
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
    CHECK_EQ_U64(test, list.ready, 0);
    CHECK(test, waive(BOOKS_ITEM_SHIFTS, 0, BOOKS_REPORT_BOTH));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, shifts_item()->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, list.ready, 1);
}

static void t_a_device_retired_before_the_month_is_not_asked(ctest_t *test) {
    books_fiscal_device_set device;
    CHECK(test, world_clean_month() && door_till());
    device = world_now()->fiscal.book.devices[1];
    device.to_day = world_day("2026-10-31");
    CHECK(test, world_fold(WORLD_TO_FISCAL, BOOKS_FISCAL_DEVICE_SET, &device, sizeof device));
    CHECK_EQ_U64(test, world_now()->fiscal.book.n_rejected, 0);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, fiscal_item()->state, MONTHCHECK_DONE);
}

CTEST_SUITE("monthcheck_fiscal",
            {"a_missing_report_names_the_device_kind_and_source", t_a_missing_report_names_the_device_kind_and_source},
            {"a_printed_report_without_a_scan", t_a_printed_report_without_a_scan},
            {"group_vat_that_does_not_add_up", t_group_vat_that_does_not_add_up},
            {"reports_that_differ_from_the_receipts", t_reports_that_differ_from_the_receipts},
            {"a_device_waiver_waives_both_report_kinds", t_a_device_waiver_waives_both_report_kinds},
            {"a_report_kind_waiver_waives_only_that_kind", t_a_report_kind_waiver_waives_only_that_kind},
            {"a_waiver_for_every_device_waives_the_item", t_a_waiver_for_every_device_waives_the_item},
            {"a_journal_device_is_checked_by_its_z_sums", t_a_journal_device_is_checked_by_its_z_sums},
            {"a_printed_report_that_differs_from_the_z_sum", t_a_printed_report_that_differs_from_the_z_sum},
            {"nights_of_a_journal_device_keep_shifts_open_until_waived",
             t_nights_of_a_journal_device_keep_shifts_open_until_waived},
            {"a_device_retired_before_the_month_is_not_asked", t_a_device_retired_before_the_month_is_not_asked})
