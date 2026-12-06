#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/books_labels/books_labels.h"

enum { TAIL_BYTES = 2048, TEXT_BYTES = 2048, NOVEMBER_FIRST = 20393 };

static const books_labels_keys keys = {.label = 1, .number = 2, .name = 3, .date = 4, .note = 5};
static unsigned char tail[TAIL_BYTES];
static char shown[TEXT_BYTES];
static rows builder;
static money_venue_venue venue;

static rows *begin(void) {
    memset(&builder, 0, sizeof builder);
    builder.bytes = tail;
    builder.capacity = sizeof tail;
    return &builder;
}

static const char *end(void) {
    core_buf_t text;
    if (!core_buf_init(&text, shown, sizeof shown)) return "";
    if (builder.overflow || rows_render(tail, builder.used, &text) != ROWS_RENDERED) return "";
    return core_buf_cstr(&text);
}

static const char *held_text(const books_labels_report *reports, size_t count, uint8_t kind, bool waived) {
    books_labels_held held = {.reports = reports, .count = count, .kind = kind, .waived = waived};
    books_labels_put_held(begin(), keys, &held);
    return end();
}

static void t_nothing_held_is_missing_or_waived(ctest_t *test) {
    CHECK_EQ_STR(test, held_text(NULL, 0, BOOKS_LABELS_REPORT_PAYMENTS, false), "payments missing");
    CHECK_EQ_STR(test, held_text(NULL, 0, BOOKS_LABELS_REPORT_VAT, true), "vat waived");
}

static void t_a_printed_report_names_its_file_and_checks(ctest_t *test) {
    books_labels_report report = {.file = 0};
    CHECK_EQ_STR(test, held_text(&report, 1, BOOKS_LABELS_REPORT_VAT, true), "vat printed (journal)");
    report.file = 12;
    report.to_check = 1;
    CHECK_EQ_STR(test, held_text(&report, 1, BOOKS_LABELS_REPORT_VAT, false), "vat printed (file 12, 1 figure to check)");
    report.to_check = 3;
    CHECK_EQ_STR(test, held_text(&report, 1, BOOKS_LABELS_REPORT_VAT, false), "vat printed (file 12, 3 figures to check)");
    report.checked = true;
    CHECK_EQ_STR(test, held_text(&report, 1, BOOKS_LABELS_REPORT_VAT, false), "vat printed (file 12, checked)");
}

static void t_z_sums_and_lev_reports_are_joined(ctest_t *test) {
    books_labels_report reports[3] = {{.file = 0, .lev = true}, {.zsum = true, .first_z = 191, .last_z = 220, .z_count = 30},
                                      {.zsum = true, .lev = true}};
    CHECK_EQ_STR(test, held_text(reports, 3, BOOKS_LABELS_REPORT_PAYMENTS, false),
                 "payments printed (journal) in BGN and Z sum Z 191-220 (30) and Z sum, no Z reports in BGN");
}

static const char *waiver_text(const books_labels_waiver *waiver) {
    books_labels_put_waiver(begin(), keys, waiver);
    return end();
}

static void t_a_waiver_names_its_subject_person_day_and_note(ctest_t *test) {
    books_labels_waiver waiver = {.venue = &venue, .note = core_str_from_cstr("no card sales"), .person = 0,
                                  .day = NOVEMBER_FIRST};
    memset(&venue, 0, sizeof venue);
    CHECK_EQ_STR(test, waiver_text(&waiver), " by nobody on 2025-11-01: no card sales.");
    waiver.subject = 2;
    waiver.of_account = true;
    CHECK_EQ_STR(test, waiver_text(&waiver), " for account 2 by nobody on 2025-11-01: no card sales.");
    waiver.subject_label = core_str_from_cstr("main");
    CHECK_EQ_STR(test, waiver_text(&waiver), " for main by nobody on 2025-11-01: no card sales.");
    waiver.of_account = false;
    waiver.subject_label = (core_str_t){NULL, 0};
    waiver.report = BOOKS_LABELS_REPORT_VAT;
    waiver.person = 4;
    CHECK_EQ_STR(test, waiver_text(&waiver), " for device 2 (vat report) by person 4 on 2025-11-01: no card sales.");
    waiver.report = BOOKS_LABELS_REPORT_BOTH;
    waiver.day = -5;
    CHECK_EQ_STR(test, waiver_text(&waiver), " for device 2 by person 4 on 1970-01-01: no card sales.");
}

CTEST_SUITE("books_labels_held",
    {"nothing_held_is_missing_or_waived", t_nothing_held_is_missing_or_waived},
    {"a_printed_report_names_its_file_and_checks", t_a_printed_report_names_its_file_and_checks},
    {"z_sums_and_lev_reports_are_joined", t_z_sums_and_lev_reports_are_joined},
    {"a_waiver_names_its_subject_person_day_and_note", t_a_waiver_names_its_subject_person_day_and_note})
