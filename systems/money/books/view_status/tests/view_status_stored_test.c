#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_status/tests/view_status_bench.h"

static bool world(void) {
    status_account_seed wallet = {.label = "wallet-eur", .opened = "2026-10-01", .currency = STATUS_EUR};
    if (!status_open()) return false;
    status_set_now("2026-12-06", 36000);
    status_person(STATUS_PERSON, "Example Person");
    return status_account(&wallet) == 1;
}

static void t_a_closing_time_at_the_extremes_prints_a_clamped_clock(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    status_close_seed seed = {.month = "2026-11-01", .person = STATUS_PERSON, .closes = 1, .closed_utc = INT64_MAX};
    CHECK(test, world());
    status_closed(&seed);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Month 2026-11: closed on 2199-12-31 01:59 by Example Person.");
    status_months()->months[0].closed_utc = INT64_MIN;
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 0), "Month 2026-11: closed on 1970-01-01 02:00 by Example Person.");
}

static void t_a_mark_time_at_the_extremes_prints_a_clamped_day(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    status_mark_seed mark = {.month = "2026-11-01", .item = BOOKS_ITEM_PAPER_INVOICES_SCANNED, .action = BOOKS_MARK_CONFIRM,
                             .person = STATUS_PERSON, .decided_utc = INT64_MAX};
    CHECK(test, world());
    status_mark(&mark);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 7), "7 paper_invoices_scanned: done (confirmed by Example Person on 2199-12-31).");
}

static void t_a_stored_count_past_its_array_is_read_as_the_array(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    CHECK(test, world());
    status_months()->n_marks = UINT32_MAX;
    status_months()->n_months = UINT32_MAX;
    status_book()->n_accounts = UINT32_MAX;
    status_fiscal()->n_devices = UINT32_MAX;
    status_venue()->people.n_people = UINT32_MAX;
    CHECK(test, strlen(status_says(&answered, "")) > 0);
}

static void t_a_label_length_past_its_room_counts_as_the_room(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    CHECK(test, world());
    status_book()->accounts[0].label_len = 255;
    memset(status_book()->accounts[0].label, 'a', BOOKS_LABEL_MAX);
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 1),
                 "1 statements: open (target 2026-12-03). aaaaaaaaaaaaaaaaaaaa: no statement from 2026-11-01; the reader "
                 "submits it with books.submit_statement.");
}

static void t_a_reopen_count_and_a_sum_at_the_extremes_print_in_full(ctest_t *test) {
    books_answered answered = status_answered(VIEW_STATUS_TOOL_REOPEN, BOOKS_OUTCOME_DONE);
    status_close_seed seed = {.month = "2026-11-01", .person = STATUS_PERSON, .closes = 1, .closed_utc = 1796838000,
                              .figures = {INT64_MIN, INT64_MAX, -1, 0, 5, 0, 0}};
    books_answered closing = status_answered(VIEW_STATUS_TOOL_CLOSE, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    answered.month_day = status_day("2026-11-01");
    answered.reopens = UINT32_MAX;
    CHECK_EQ_STR(test, status_row(status_says(&answered, "r"), 0), "Reopened 2026-11 (reopen 4294967295): r.");
    status_closed(&seed);
    closing.month_day = status_day("2026-11-01");
    CHECK_EQ_STR(test, status_row(status_says(&closing, ""), 1),
                 "Figures stored: bank net -92233720368547758.08 EUR; cash net 92233720368547758.07 EUR; invoices -0.01 EUR; "
                 "receipts 0.00 EUR; fiscal 0.05 EUR; undocumented 0.00 EUR; shift pay 0.00 EUR.");
}

CTEST_SUITE("view_status_stored", {"a_closing_time_at_the_extremes_prints_a_clamped_clock", t_a_closing_time_at_the_extremes_prints_a_clamped_clock},
            {"a_mark_time_at_the_extremes_prints_a_clamped_day", t_a_mark_time_at_the_extremes_prints_a_clamped_day},
            {"a_stored_count_past_its_array_is_read_as_the_array", t_a_stored_count_past_its_array_is_read_as_the_array},
            {"a_label_length_past_its_room_counts_as_the_room", t_a_label_length_past_its_room_counts_as_the_room},
            {"a_reopen_count_and_a_sum_at_the_extremes_print_in_full", t_a_reopen_count_and_a_sum_at_the_extremes_print_in_full})
