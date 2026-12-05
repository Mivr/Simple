#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_status/tests/view_status_bench.h"

enum { DECIDED_S = 1796112000 };

static bool world(void) {
    status_account_seed wallet = {.label = "wallet-eur", .opened = "2026-10-01", .currency = STATUS_EUR};
    if (!status_open()) return false;
    status_set_now("2026-12-06", 36000);
    status_person(STATUS_PERSON, "Example Person");
    return status_account(&wallet) == 1;
}

static void mark(uint8_t item, uint8_t action, uint8_t subject, const char *note) {
    status_mark_seed seed = {.month = "2026-11-01", .item = item, .action = action, .subject = subject,
                             .person = STATUS_PERSON, .decided_utc = DECIDED_S, .note = note};
    status_mark(&seed);
}

static void settle_all_but(uint8_t left) {
    for (uint8_t item = 1; item <= BOOKS_ITEM_SHIFTS; item++) {
        if (item != left) mark(item, BOOKS_MARK_WAIVE, 0, "Checked by hand");
    }
    if (left != BOOKS_ITEM_PAPER_INVOICES_SCANNED) mark(BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, 0, NULL);
    if (left != BOOKS_ITEM_UNDOCUMENTED_REVIEWED) mark(BOOKS_ITEM_UNDOCUMENTED_REVIEWED, BOOKS_MARK_CONFIRM, 0, NULL);
}

static void t_a_ready_month_says_so(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    const char *text;
    CHECK(test, world());
    settle_all_but(0);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0),
                 "Month 2026-11: open, not ready (0 steps open; closing is possible from 2026-12-08).");
    status_set_now("2026-12-09", 36000);
    text = status_says(&answered, "");
    CHECK_EQ_STR(test, status_row(text, 0), "Month 2026-11: open, ready to close.");
    CHECK_EQ_STR(test, status_row(text, 6), "6 shifts: waived. Waived by Example Person on 2026-12-01: Checked by hand.");
    CHECK_EQ_STR(test, status_row(text, 8), "8 undocumented_reviewed: done (confirmed by Example Person on 2026-12-01).");
    CHECK_EQ_STR(test, status_row(text, 9), "9 package_sent: after closing.");
    CHECK_EQ_U64(test, status_rows(text), 10);
}

static void t_one_open_step_is_counted_in_the_singular(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    CHECK(test, world());
    settle_all_but(BOOKS_ITEM_UNDOCUMENTED_REVIEWED);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0),
                 "Month 2026-11: open, not ready (1 step open; closing is possible from 2026-12-08).");
    status_set_now("2026-12-09", 36000);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Month 2026-11: open, not ready (1 step open).");
}

static void t_the_day_of_the_step_is_the_day_of_the_event(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    static status_capture capture;
    status_direct given = {.tail = (const unsigned char *)"", .time_us = INT64_MIN};
    core_str_t text;
    bool is_error = false;
    CHECK(test, world());
    settle_all_but(BOOKS_ITEM_UNDOCUMENTED_REVIEWED);
    status_direct_run(&answered, &given, &capture);
    CHECK(test, status_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK(test, memcmp(text.ptr, "Month 2026-11: open, not ready (1 step open; closing is possible from 2026-12-08).\n", 82) == 0);
}

static void t_a_closed_month_names_who_closed_it_and_when(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    status_close_seed seed = {.month = "2026-11-01", .person = STATUS_PERSON, .closes = 2, .closed_utc = 1796838000};
    CHECK(test, world());
    status_closed(&seed);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Month 2026-11: closed on 2026-12-09 19:40 by Example Person (closed 2 times).");
    status_months()->months[0].closes = 1;
    status_months()->months[0].closed_by = 0;
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Month 2026-11: closed on 2026-12-09 19:40 by nobody.");
    status_months()->months[0].closed_by = 77;
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Month 2026-11: closed on 2026-12-09 19:40 by person 77.");
}

static void t_a_closed_month_whose_figures_moved_says_which(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    status_close_seed seed = {.month = "2026-11-01", .person = STATUS_PERSON, .closes = 1, .closed_utc = 1796838000,
                              .figures = {0, 500, 700, 900, 0, 0, 1100}};
    CHECK(test, world());
    status_closed(&seed);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0),
                 "Month 2026-11: closed on 2026-12-09 19:40 by Example Person. Figures changed since: cash net, invoices, "
                 "receipts, shift pay.");
}

static void t_a_package_item_of_a_closed_month_reads_like_the_others(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    status_close_seed seed = {.month = "2026-11-01", .person = STATUS_PERSON, .closes = 1, .closed_utc = 1796838000};
    CHECK(test, world());
    status_set_now("2026-12-11", 36000);
    status_closed(&seed);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 9),
                 "9 package_sent: open (target 2026-12-10). Build the package with the pack program, send it, then confirm.");
}

static void t_a_waiver_for_one_account_follows_the_open_gap(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    status_account_seed leva = {.label = "leva", .opened = "2026-10-01", .currency = STATUS_BGN};
    CHECK(test, world());
    CHECK(test, status_account(&leva) == 2);
    mark(BOOKS_ITEM_STATEMENTS, BOOKS_MARK_WAIVE, 1, "Bank late");
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 1),
                 "1 statements: open (target 2026-12-03). leva: no statement from 2026-11-01; the reader submits it with "
                 "books.submit_statement. Waived for wallet-eur by Example Person on 2026-12-01: Bank late.");
}

static void t_a_device_waiver_names_the_report_kind_in_the_line(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    status_device_seed bar = {.label = "bar-1", .from = "2026-01-01", .register_kind = BOOKS_REGISTER_BAR};
    CHECK(test, world());
    CHECK(test, status_device(&bar) == 1);
    status_mark(&(status_mark_seed){.month = "2026-11-01", .item = BOOKS_ITEM_FISCAL, .action = BOOKS_MARK_WAIVE,
                                    .subject = 1, .report = BOOKS_REPORT_PAYMENTS, .person = STATUS_PERSON,
                                    .decided_utc = DECIDED_S, .note = "Roll lost"});
    CHECK(test, strstr(status_row(status_says(&answered, ""), 2), " Waived for bar-1 (payments report) by Example Person on 2026-12-01: Roll lost.") != NULL);
}

static void t_a_checklist_that_cannot_be_computed_says_so(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    CHECK(test, world());
    answered.month_day += 4;
    CHECK(test, status_error_is(&answered, "", "Refused: the checklist could not be computed.\n"));
}

static void t_aligned_lines_follow_the_column(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    books_answered confirmed = status_confirm("2026-11-01", BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, BOOKS_OUTCOME_DONE);
    const char *text;
    CHECK(test, world());
    settle_all_but(0);
    text = status_says(&answered, "");
    CHECK(test, strstr(text, "  ") == NULL);
    CHECK(test, strstr(status_says(&confirmed, ""), "  ") == NULL);
    CHECK(test, strstr(text, "\n ") == NULL && text[0] != ' ');
}

CTEST_SUITE("view_status_month", {"a_ready_month_says_so", t_a_ready_month_says_so},
            {"one_open_step_is_counted_in_the_singular", t_one_open_step_is_counted_in_the_singular},
            {"the_day_of_the_step_is_the_day_of_the_event", t_the_day_of_the_step_is_the_day_of_the_event},
            {"a_closed_month_names_who_closed_it_and_when", t_a_closed_month_names_who_closed_it_and_when},
            {"a_closed_month_whose_figures_moved_says_which", t_a_closed_month_whose_figures_moved_says_which},
            {"a_package_item_of_a_closed_month_reads_like_the_others", t_a_package_item_of_a_closed_month_reads_like_the_others},
            {"a_waiver_for_one_account_follows_the_open_gap", t_a_waiver_for_one_account_follows_the_open_gap},
            {"a_device_waiver_names_the_report_kind_in_the_line", t_a_device_waiver_names_the_report_kind_in_the_line},
            {"a_checklist_that_cannot_be_computed_says_so", t_a_checklist_that_cannot_be_computed_says_so},
            {"aligned_lines_follow_the_column", t_aligned_lines_follow_the_column})
