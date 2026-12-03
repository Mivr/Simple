#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

static const books_receipt cash_ten = {MONEY_REG_DOOR, MONEY_RECEIPT_SALE, 1000, 0};

static money_answered_cash_books summary(const char *from, const char *until) {
    return books_range(MONEY_TOOL_GET_CASH_SUMMARY, from, until);
}

static bool till_entry(const char *date, uint8_t till, int32_t cents) {
    books_entry entry = books_entry_of(date, LEDGER_SHARED_IN, cents);
    entry.till = till;
    entry.counterparty = "Door till";
    entry.note = "door";
    return books_add(&entry) != 0;
}

static void t_the_summary_compares_till_cash_with_the_receipts(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-12-04", "2026-12-05");
    CHECK(test, books_story(1));
    CHECK(test, books_says(&answered,
        "Cash ledger from 2026-12-04 to 2026-12-05 (2 nights). Amounts in EUR.\n"
        "Book balance before 2026-12-04: 1200.00; after 2026-12-05: 1849.30; change +649.30.\n"
        "In 822.30 in 2 entries; out 173.00 in 4 entries; 1 voided entry not counted.\n"
        "in income/operations 822.30 (2 entries)\n"
        "out expense/operations 150.00 (2 entries)\n"
        "out expense/supplies 18.50 (1 entry)\n"
        "out correction/count_reconciliation 4.50 (1 entry)\n"
        "Till cash booked: 822.30 in 2 entries.\n"
        "Counts: 1: exact 0, till change 1, recheck 0, real gap 0; differences sum -4.50; 1 booked as a correction.\n"
        "Till cash against the POS receipts (cash paid on the night's receipts, refunds subtracted, tips recorded at the POS "
        "included):\n"
        "2026-12-04 Fri | POS cash 395.00 | booked 395.00 | difference +0.00\n"
        "2026-12-05 Sat | POS cash 429.70 | booked 427.30 | difference -2.40\n"
        "POS cash 824.70 on 2 nights; till cash booked on those nights 822.30; difference -2.40; 0 nights not booked.\n"));
}

static void t_the_summary_sums_by_kind_and_category(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-11-09", "2026-11-17");
    CHECK(test, books_story_month());
    CHECK(test, books_says(&answered,
        "Cash ledger from 2026-11-09 to 2026-11-17 (9 nights). Amounts in EUR.\n"
        "Book balance before 2026-11-09: 603.00; after 2026-11-17: 489.30; change -113.70.\n"
        "In 432.50 in 4 entries; out 546.20 in 5 entries.\n"
        "in transfer/staff_advance 50.00 (1 entry)\n"
        "in transfer/owner_transfer 300.00 (1 entry)\n"
        "in transfer/pass_through 80.00 (1 entry)\n"
        "in correction/count_reconciliation 2.50 (1 entry)\n"
        "out refund/operations 15.00 (1 entry)\n"
        "out transfer/staff_advance 50.00 (1 entry)\n"
        "out transfer/owner_transfer 400.00 (1 entry)\n"
        "out transfer/pass_through 80.00 (1 entry)\n"
        "out correction/count_reconciliation 1.20 (1 entry)\n"
        "Counts: none.\n"));
}

static int64_t cells_sum(const char *text, const char *start) {
    int64_t sum = 0;
    for (size_t index = 0; *books_line(text, index) != 0; index++) {
        const char *line = books_line(text, index);
        const char *open = strrchr(line, '(');
        if (strncmp(line, start, strlen(start)) != 0 || open == NULL || open == line) continue;
        while (open > line && open[-1] == ' ') open--;
        while (open > line && open[-1] != ' ') open--;
        sum += books_cents_after(open - 1, " ");
    }
    return sum;
}

static void t_the_month_summary_cells_add_up_to_the_flows(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-11-01", "2026-11-30");
    const char *text;
    CHECK(test, books_story_month());
    text = books_text(&answered, &(bool){false});
    CHECK_EQ_STR(test, books_line(text, 2), "In 1788.00 in 10 entries; out 918.00 in 13 entries; 1 voided entry not counted.");
    CHECK_EQ_I64(test, cells_sum(text, "in "), books_cents_after(books_line(text, 2), "In "));
    CHECK_EQ_I64(test, cells_sum(text, "out "), books_cents_after(books_line(text, 2), "; out "));
    CHECK(test, strstr(text, "voided entry not counted.\nin income/operations 855.50 (5 entries)\n") != NULL);
    CHECK(test, strstr(text, "\nin opening/operations 500.00 (1 entry)\nout expense/operations 70.00 (2 entries)\n") != NULL);
    CHECK(test, strstr(text, "\nTill cash booked: 810.50 in 4 entries.\n") != NULL);
    CHECK(test, strstr(text, "\nCounts: 3: exact 1, till change 2, recheck 0, real gap 0; differences sum -14.30; 1 booked as a "
                             "correction.\n") != NULL);
}

static void t_the_month_summary_lists_the_nights_with_till_cash(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-11-01", "2026-11-30");
    CHECK(test, books_story_month());
    CHECK(test, strstr(books_text(&answered, &(bool){false}),
        "included):\n"
        "2026-11-02 Mon | POS cash 0.00 | booked 460.50 | difference +460.50\n"
        "2026-11-22 Sun | POS cash 0.00 | booked 200.00 | difference +200.00\n"
        "2026-11-25 Wed | POS cash 150.00 | booked 150.00 | difference +0.00\n"
        "POS cash 150.00 on 3 nights; till cash booked on those nights 810.50; difference +660.50; 0 nights not booked.\n")
        != NULL);
}

static void t_the_summary_shows_unbooked_and_imported_nights(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-12-01", "2026-12-03");
    CHECK(test, books_open());
    CHECK(test, books_totals("2026-12-01", 70000, 28000) && books_receipts(80, 2, "2026-12-02", &cash_ten));
    CHECK(test, books_taken(books_local("2026-12-04", 12, 0)) && till_entry("2026-12-01", LEDGER_SHARED_TILL_DOOR, 28000));
    CHECK(test, strstr(books_text(&answered, &(bool){false}),
        "included):\n"
        "2026-12-01 Tue | POS cash not known (imported night totals) | booked 280.00\n"
        "2026-12-02 Wed | POS cash 20.00 | booked none | not booked\n"
        "POS cash 20.00 on 1 night; till cash booked on that night 0.00; difference -20.00; 1 night not booked; 1 night of "
        "imported night totals left out.\n") != NULL);
}

static void t_only_imported_nights_close_with_what_was_left_out(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-12-01", "2026-12-02");
    CHECK(test, books_open());
    CHECK(test, books_totals("2026-12-01", 70000, 28000) && books_totals("2026-12-02", 50000, 20000));
    CHECK(test, till_entry("2026-12-01", LEDGER_SHARED_TILL_DOOR, 28000) && till_entry("2026-12-02", LEDGER_SHARED_TILL_BAR, 50000));
    CHECK(test, strstr(books_text(&answered, &(bool){false}),
        "\n2026-12-02 Wed | POS cash not known (imported night totals) | booked 500.00\n"
        "POS cash 0.00 on 0 nights; till cash booked on those nights 0.00; difference +0.00; 0 nights not booked; 2 nights "
        "of imported night totals left out.\n") != NULL);
}

static void t_a_running_night_is_marked_not_final(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-12-05", "2026-12-05");
    CHECK(test, books_open());
    CHECK(test, books_receipts(70, 4, "2026-12-05", &cash_ten) && books_taken(books_local("2026-12-06", 1, 0)));
    CHECK(test, till_entry("2026-12-05", LEDGER_SHARED_TILL_BOTH, 4000));
    CHECK(test, strstr(books_text(&answered, &(bool){false}),
                       "\n2026-12-05 Sat | POS cash 40.00, not final | booked 40.00 | difference +0.00\n") != NULL);
}

static void t_the_lists_after_a_void_mark_it_and_leave_it_out_of_sums(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-12-04", "2026-12-04");
    const char *text;
    books_entry door = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 10000);
    books_entry ice = books_entry_of("2026-12-04", LEDGER_SHARED_OUT, 1500);
    ice.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    CHECK(test, books_open() && books_add(&door) == 1u && books_add(&ice) == 2u);
    CHECK(test, books_void(2, "duplicate", BOOKS_ANA, books_local("2026-12-06", 18, 0)));
    text = books_text(&answered, &(bool){false});
    CHECK_EQ_STR(test, books_line(text, 2), "In 100.00 in 1 entry; out 0.00 in 0 entries; 1 voided entry not counted.");
    answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-04", "2026-12-04");
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "2026-12-04 entry 2: VOIDED, was out 15.00 |") != NULL);
    CHECK_EQ_STR(test, books_line(books_text(&answered, &(bool){false}), 3), "Book balance after 2026-12-04: 100.00.");
    answered = summary("2026-12-04", "2026-12-04");
    text = books_text(&answered, &(bool){false});
    CHECK(test, strstr(text, "expense/supplies") == NULL);
}

static void t_an_empty_ledger_summary_says_counts_none(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-12-01", "2026-12-01");
    CHECK(test, books_open());
    CHECK(test, books_says(&answered,
        "Cash ledger from 2026-12-01 to 2026-12-01 (1 night). Amounts in EUR.\n"
        "Book balance before 2026-12-01: 0.00; after 2026-12-01: 0.00; change +0.00.\n"
        "In 0.00 in 0 entries; out 0.00 in 0 entries.\n"
        "Counts: none.\n"));
}

static void t_a_night_booked_by_hand_without_receipts_is_listed(ctest_t *test) {
    money_answered_cash_books answered = summary("2026-12-03", "2026-12-03");
    CHECK(test, books_open() && till_entry("2026-12-03", LEDGER_SHARED_TILL_BAR, 3000));
    CHECK(test, strstr(books_text(&answered, &(bool){false}),
                       "\n2026-12-03 Thu | POS cash 0.00 | booked 30.00 | difference +30.00\n") != NULL);
}

CTEST_SUITE("view_cash_books_summary",
            {"the_summary_compares_till_cash_with_the_receipts", t_the_summary_compares_till_cash_with_the_receipts},
            {"the_summary_sums_by_kind_and_category", t_the_summary_sums_by_kind_and_category},
            {"the_month_summary_cells_add_up_to_the_flows", t_the_month_summary_cells_add_up_to_the_flows},
            {"the_month_summary_lists_the_nights_with_till_cash", t_the_month_summary_lists_the_nights_with_till_cash},
            {"the_summary_shows_unbooked_and_imported_nights", t_the_summary_shows_unbooked_and_imported_nights},
            {"only_imported_nights_close_with_what_was_left_out", t_only_imported_nights_close_with_what_was_left_out},
            {"a_running_night_is_marked_not_final", t_a_running_night_is_marked_not_final},
            {"the_lists_after_a_void_mark_it_and_leave_it_out_of_sums", t_the_lists_after_a_void_mark_it_and_leave_it_out_of_sums},
            {"an_empty_ledger_summary_says_counts_none", t_an_empty_ledger_summary_says_counts_none},
            {"a_night_booked_by_hand_without_receipts_is_listed", t_a_night_booked_by_hand_without_receipts_is_listed})
