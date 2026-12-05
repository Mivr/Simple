#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_devices/tests/view_devices_bench.h"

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

static bool bar_payments(void) {
    devices_report_seed seed = {.device = DEVICES_BAR, .kind = BOOKS_REPORT_PAYMENTS, .month = "2026-11-01", .file = 1402,
                                .flags = BOOKS_REPORT_CHECKED};
    memcpy(seed.amounts, (int64_t[BOOKS_AMOUNTS]){210450, 331020, 0, 541470, 1200}, sizeof seed.amounts);
    return devices_november() && devices_report(&seed);
}

static books_answered report_done(uint8_t outcome, uint8_t device, uint8_t kind, uint8_t source) {
    books_answered answered = devices_answered(VIEW_DEVICES_TOOL_REPORT, outcome);
    answered.device = device;
    answered.report = kind;
    answered.report_source = source;
    answered.month_day = devices_day("2026-11-01");
    return answered;
}

static void t_a_recorded_report_is_followed_by_its_register_block(ctest_t *test) {
    books_answered answered = report_done(BOOKS_OUTCOME_DONE, DEVICES_BAR, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED);
    CHECK(test, bar_payments());
    const char *const parts[2] = {"Recorded the payments report (printed) of bar-1 for 2026-11.\n", bar_block};
    CHECK(test, bar_payments());
    CHECK_EQ_STR(test, devices_says(&answered), devices_joined(parts, 2));
}

static void t_an_unchanged_report_is_followed_by_its_register_block(ctest_t *test) {
    books_answered answered = report_done(BOOKS_OUTCOME_UNCHANGED, DEVICES_BAR, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED);
    const char *const parts[2] = {"Unchanged: the payments report (printed) of bar-1 for 2026-11 is already recorded.\n", bar_block};
    CHECK(test, bar_payments());
    CHECK_EQ_STR(test, devices_says(&answered), devices_joined(parts, 2));
}

static void t_a_device_outside_the_mirror_shows_its_figures_and_problems(ctest_t *test) {
    books_answered answered = report_done(BOOKS_OUTCOME_DONE, DEVICES_DOOR, BOOKS_REPORT_VAT, BOOKS_REPORT_ZSUM);
    CHECK(test, devices_november());
    CHECK_EQ_STR(test, devices_says(&answered),
                 "Recorded the vat report (Z sum) of door-1 for 2026-11.\n"
                 "Door:\n"
                 "  door-1 (datecs, not mirrored): payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30); printed: none.\n"
                 "    payments: cash 1520.40, card 1310.20, other 0.00, total 2830.60, storno 0.00\n"
                 "    vat: A 0.00 at 0.00 %, B 2830.60 at 20.00 %, V 0.00 at 20.00 %, G 0.00 at 9.00 %, VAT 471.77\n"
                 "    ok\n");
}

static void t_a_month_that_is_not_the_first_shows_only_the_register_title(ctest_t *test) {
    books_answered answered = report_done(BOOKS_OUTCOME_DONE, DEVICES_BAR, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED);
    answered.month_day = devices_day("2026-11-15");
    CHECK(test, devices_november());
    CHECK_EQ_STR(test, devices_says(&answered), "Recorded the payments report (printed) of bar-1 for 2026-11.\nBar:\n");
}

static void t_a_register_not_held_by_the_comparison_is_not_available(ctest_t *test) {
    devices_device_seed bar = {.label = "bar-1", .serial = "XB000101", .memory = "50000101", .vendor = BOOKS_VENDOR_DAISY,
                               .register_kind = BOOKS_REGISTER_BAR, .mirror = BOOKS_MIRROR_POS, .pos_register = 2,
                               .from = "2025-06-01"};
    books_answered answered = report_done(BOOKS_OUTCOME_DONE, DEVICES_BAR, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED);
    CHECK(test, devices_open() && devices_device(&bar) == DEVICES_BAR);
    devices_book()->devices[0].register_kind = 9;
    CHECK_EQ_STR(test, devices_says(&answered),
                 "Recorded the payments report (printed) of bar-1 for 2026-11.\n"
                 "Other:\n"
                 "  bar-1 (daisy, pos 2): payments missing, vat missing.\n"
                 "  Not available: sales.\n");
}

static void t_a_report_refused_for_a_mirrored_device_says_printed_only(ctest_t *test) {
    books_answered answered = report_done(BOOKS_OUTCOME_REFUSED, DEVICES_BAR, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_ZSUM);
    answered.refusal = VIEW_DEVICES_REFUSAL_PRINTED_ONLY;
    CHECK(test, devices_november());
    CHECK(test, devices_error_is(&answered, "",
                                 "Refused: bar-1 is mirrored through the POS; its reports are printed, not summed. Nothing changed.\n"));
}

static bool refused_with(uint8_t reason, uint8_t kind, uint8_t source, const char *words) {
    books_answered answered = report_done(BOOKS_OUTCOME_REFUSED, DEVICES_BAR, kind, source);
    answered.reason = reason;
    return devices_error_is(&answered, "", words);
}

static void t_a_report_refused_by_the_book_uses_the_old_words(ctest_t *test) {
    CHECK(test, devices_november());
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_PERSON_DECIDED, 1, 1,
                             "Refused: a person already checked the payments report (printed) of bar-1 for 2026-11; give "
                             "checked true to replace it. Nothing changed.\n"));
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_CLOSED, 1, 1, "Refused: 2026-11 is closed; reopen it first. Nothing changed.\n"));
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_NOT_ACTIVE, 2, 2, "Refused: bar-1 was not in use in 2026-11; nothing changed.\n"));
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_BAD_AMOUNT, 1, 1, "Refused: a figure is above 100000000 in size; nothing changed.\n"));
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_BAD_DATE, 1, 1,
                             "Refused: the days, the month or the Z numbers are not valid; nothing changed.\n"));
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_BAD_FIELD, 1, 1,
                             "Refused: the report is not valid (a field outside its limits); nothing changed.\n"));
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_FULL, 1, 1, "Refused: the list of fiscal reports is full (1024); nothing changed.\n"));
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_UNKNOWN, 1, 1, "Refused: device 1 is not known; nothing changed.\n"));
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_FIXED, 1, 1,
                             "Refused: serial, fiscal memory, vendor, mirror and register cannot change; add the device again "
                             "from the first of a month. Nothing changed.\n"));
    CHECK(test, refused_with(42, 1, 1, "Refused: the change is not valid (reason 42); nothing changed.\n"));
}

static void t_a_semicolon_in_a_label_changes_the_ending(ctest_t *test) {
    CHECK(test, devices_november());
    devices_book()->devices[0].label[1] = ';';
    CHECK(test, refused_with(BOOKS_FISCAL_REJECT_NOT_ACTIVE, 2, 2, "Refused: b;r-1 was not in use in 2026-11. Nothing changed.\n"));
}

CTEST_SUITE("view_devices_report",
    {"a_recorded_report_is_followed_by_its_register_block", t_a_recorded_report_is_followed_by_its_register_block},
    {"an_unchanged_report_is_followed_by_its_register_block", t_an_unchanged_report_is_followed_by_its_register_block},
    {"a_device_outside_the_mirror_shows_its_figures_and_problems", t_a_device_outside_the_mirror_shows_its_figures_and_problems},
    {"a_month_that_is_not_the_first_shows_only_the_register_title", t_a_month_that_is_not_the_first_shows_only_the_register_title},
    {"a_register_not_held_by_the_comparison_is_not_available", t_a_register_not_held_by_the_comparison_is_not_available},
    {"a_report_refused_for_a_mirrored_device_says_printed_only", t_a_report_refused_for_a_mirrored_device_says_printed_only},
    {"a_report_refused_by_the_book_uses_the_old_words", t_a_report_refused_by_the_book_uses_the_old_words},
    {"a_semicolon_in_a_label_changes_the_ending", t_a_semicolon_in_a_label_changes_the_ending})
