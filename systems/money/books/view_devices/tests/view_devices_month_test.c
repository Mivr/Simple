#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_devices/tests/view_devices_bench.h"

static const char door_block[] =
    "Door:\n"
    "  door-1 (datecs, not mirrored): payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30); printed: none.\n"
    "    payments: cash 1520.40, card 1310.20, other 0.00, total 2830.60, storno 0.00\n"
    "    vat: A 0.00 at 0.00 %, B 2830.60 at 20.00 %, V 0.00 at 20.00 %, G 0.00 at 9.00 %, VAT 471.77\n"
    "    ok\n";

static const char tip_line[] = "The VAT split from receipts assumes the tip line is the only group A item.\n";

static const char bar_block[] =
    "Bar:\n"
    "  bar-1 (daisy, pos 2): payments printed (file 1402, checked), vat printed (file 1403, 2 figures to check).\n"
    "  cash: reports 2104.50, receipts 2104.50, difference 0.00\n"
    "  card: reports 3310.20, receipts 3295.20, difference 15.00\n"
    "  other: reports 0.00, receipts 0.00, difference 0.00\n"
    "  total: reports 5414.70, receipts 5399.70, difference 15.00\n"
    "  storno: reports 12.00, receipts 12.00, difference 0.00\n"
    "  group_a: reports 210.30, receipts 210.30, difference 0.00\n"
    "  group_b: reports 5204.40, receipts 5189.40, difference 15.00\n"
    "  group_v: reports 0.00, receipts 0.00, difference 0.00\n"
    "  group_g: reports 0.00, receipts 0.00, difference 0.00\n"
    "  vat: report 867.40, from the groups 867.40\n"
    "  differences above 1.00 EUR: card 15.00, total 15.00, group_b 15.00\n";

static void t_the_month_report_is_exact_with_a_mirrored_and_an_outside_device(ctest_t *test) {
    devices_report_seed seed = {.device = DEVICES_BAR, .kind = BOOKS_REPORT_PAYMENTS, .month = "2026-11-01", .file = 1402,
                                .flags = BOOKS_REPORT_CHECKED};
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_MONTH, "2026-11-01", true);
    const char *const parts[5] = {"Fiscal reports 2026-11: not ok.\n", tip_line, door_block, bar_block,
                                  "Figures waiting for a person's check: bar-1 vat: group_a, group_b.\n"};
    memcpy(seed.amounts, (int64_t[BOOKS_AMOUNTS]){210450, 331020, 0, 541470, 1200}, sizeof seed.amounts);
    CHECK(test, devices_november() && devices_report(&seed));
    CHECK_EQ_STR(test, devices_says(&answered), devices_joined(parts, 5));
}

static void t_a_month_without_a_device_in_use_says_so(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_MONTH, "2024-01-01", false);
    CHECK(test, devices_november());
    CHECK_EQ_STR(test, devices_says(&answered), "Fiscal reports 2024-01: no fiscal device was in use.\n");
}

static void t_a_month_in_order_has_nothing_waiting(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_MONTH, "2026-11-01", false);
    const char *const parts[4] = {"Fiscal reports 2026-11: ok.\n", tip_line, door_block, "No figures wait for a check.\n"};
    CHECK(test, devices_open() && devices_door());
    CHECK_EQ_STR(test, devices_says(&answered), devices_joined(parts, 4));
}

static void t_several_figures_waiting_are_listed_with_semicolons(ctest_t *test) {
    devices_report_seed seed = {.device = DEVICES_BAR, .kind = BOOKS_REPORT_PAYMENTS, .month = "2026-11-01", .review = 31};
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_MONTH, "2026-11-01", true);
    memcpy(seed.amounts, (int64_t[BOOKS_AMOUNTS]){1, 2, 3, 4, 5}, sizeof seed.amounts);
    CHECK(test, devices_november() && devices_report(&seed));
    CHECK(test, strstr(devices_says(&answered),
                       "Figures waiting for a person's check: bar-1 payments: cash, card, other, total, storno; bar-1 vat: "
                       "group_a, group_b.\n") != NULL ||
                strstr(devices_says(&answered), "bar-1 vat: group_a, group_b; bar-1 payments: cash, card, other, total, storno.\n") != NULL);
}

CTEST_SUITE("view_devices_month",
    {"the_month_report_is_exact_with_a_mirrored_and_an_outside_device", t_the_month_report_is_exact_with_a_mirrored_and_an_outside_device},
    {"a_month_without_a_device_in_use_says_so", t_a_month_without_a_device_in_use_says_so},
    {"a_month_in_order_has_nothing_waiting", t_a_month_in_order_has_nothing_waiting},
    {"several_figures_waiting_are_listed_with_semicolons", t_several_figures_waiting_are_listed_with_semicolons})
