#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

static const char lemons_line[] =
    "2026-12-04 entry 401: out 18.50 | expense/supplies | Lemon Stall | balance 1181.50 | by Ana Petrova 2026-12-04 "
    "19:05 | note: lemons and limes for the bar\n";
static const char friday_line[] =
    "2026-12-04 entry 402: in 395.00 | income/operations | till both registers (POS) | POS cash | balance 1576.50 | by "
    "Ana Petrova 2026-12-05 12:30 | note: Cash of 88 POS receipts of night 2026-12-04, refunds subtracted, tips "
    "recorded at the POS included.\n";
static const char shift_line[] =
    "2026-12-04 entry 403: out 80.00 | expense/operations | Boris Kolev | balance 1496.50 | by Ana Petrova 2026-12-05 "
    "12:34 | note: bar shift, paid in cash\n";
static const char replaced_line[] =
    "2026-12-05 entry 404: VOIDED, was out 60.00 | expense/operations | DJ Example | balance 1496.50 | by Boris Kolev "
    "2026-12-06 03:10 | voided by Ana Petrova 2026-12-06 03:40: wrong amount; replaced by entry 405 | note: set fee\n";
static const char fee_line[] =
    "2026-12-05 entry 405: out 70.00 | expense/operations | DJ Example | balance 1426.50 | by Ana Petrova 2026-12-06 "
    "03:41 | replaces entry 404 | note: set fee\n";
static const char saturday_line[] =
    "2026-12-05 entry 406: in 427.30 | income/operations | till both registers (POS) | POS cash | balance 1853.80 | by "
    "Ana Petrova 2026-12-06 03:50 | note: Cash of 97 POS receipts of night 2026-12-05, refunds subtracted, tips "
    "recorded at the POS included. Night not final: receipts taken in up to 2026-12-06 03:41.\n";
static const char count_line[] =
    "2026-12-05 count 41: counted 1849.30 = 4x100 + 20x50 + 21x20 + 2x10 + 1x5 + coins 4.30 | book 1853.80 | "
    "difference -4.50 (within 10.00: till change) | by Ana Petrova 2026-12-06 03:55 | difference booked as entry 407 | "
    "note: coins in the bar drawer not counted\n";
static const char correction_line[] =
    "2026-12-05 entry 407: out 4.50 | correction/count_reconciliation | (none) | balance 1849.30 | by Ana Petrova "
    "2026-12-06 03:55 | correction of count 41\n";

static char expected[16384];

static const char *joined(const char *const *parts, size_t count) {
    expected[0] = 0;
    for (size_t slot = 0; slot < count; slot++) strcat(expected, parts[slot]);
    return expected;
}

static void t_the_history_holds_four_hundred_entries_and_forty_counts(ctest_t *test) {
    CHECK(test, books_story(0));
    CHECK_EQ_U64(test, books_ledger()->n_entries, 400);
    CHECK_EQ_U64(test, books_ledger()->n_counts, 40);
    CHECK_EQ_I64(test, money_ledger_shared_balance(books_ledger()), 120000);
}

static void t_the_two_nights_list_line_by_line(ctest_t *test) {
    const char *const parts[] = {
        "8 lines in the cash ledger from 2026-12-04 to 2026-12-05. Amounts in EUR. Book balance before 2026-12-04: "
        "1200.00.\n",
        lemons_line, friday_line, shift_line, replaced_line, fee_line, saturday_line, count_line, correction_line,
        "Book balance after 2026-12-05: 1849.30.\n"};
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-04", "2026-12-05");
    CHECK(test, books_story(1));
    CHECK_EQ_STR(test, books_text(&answered, &(bool){false}), joined(parts, 10));
}

static money_answered_cash_books month_list(void) {
    return books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-11-01", "2026-11-30");
}

static bool breaks_the_running_balance(const char *text) {
    int64_t balance = books_cents_after(books_line(text, 0), "Book balance before 2026-11-01: ");
    for (size_t index = 1; *books_line(text, index) != 0; index++) {
        const char *line = books_line(text, index);
        const char *head = strstr(line, ": ");
        if (strncmp(line, "Book balance after ", 19) == 0) return books_cents_after(line, ": ") != balance;
        if (strlen(line) < 17 || strncmp(line + 10, " entry ", 7) != 0 || head == NULL) continue;
        if (strncmp(head, ": in ", 5) == 0) balance += books_cents_after(head, ": in ");
        if (strncmp(head, ": out ", 6) == 0) balance -= books_cents_after(head, ": out ");
        if (books_cents_after(line, "| balance ") != balance) return true;
    }
    return true;
}

static void t_every_line_of_the_month_carries_the_running_balance(ctest_t *test) {
    money_answered_cash_books answered = month_list();
    const char *text;
    CHECK(test, books_story_month());
    text = books_text(&answered, &(bool){false});
    CHECK_EQ_STR(test, books_line(text, 0), "27 lines in the cash ledger from 2026-11-01 to 2026-11-30. Amounts in EUR. "
                                            "Book balance before 2026-11-01: 0.00.");
    CHECK(test, !breaks_the_running_balance(text));
    CHECK_EQ_I64(test, money_ledger_shared_balance(books_ledger()), 87000);
}

static void t_the_month_lists_each_kind_with_its_own_words(ctest_t *test) {
    money_answered_cash_books answered = month_list();
    const char *text;
    CHECK(test, books_story_month());
    text = books_text(&answered, &(bool){false});
    CHECK_EQ_STR(test, books_line(text, 1), "2026-11-01 entry 1: in 500.00 | opening/operations | Owner | balance 500.00 "
                                            "| by Ana Petrova 2026-11-30 23:00 | note: opening float");
    CHECK(test, strstr(text, "2026-11-02 entry 2: in 120.00 | income/operations | till door | Door till | balance 620.00") != NULL);
    CHECK(test, strstr(text, "2026-11-12 entry 13: out 50.00 | transfer/staff_advance | Вера Иванова | balance 438.00 | "
                             "by Ana Petrova 2026-11-30 23:00 | note: аванс\n") != NULL);
    CHECK(test, strstr(text, "2026-11-20 count 1: counted 534.30 | book 534.30 | difference +0.00 (exact) | by Ana Petrova "
                             "2026-11-30 23:00\n") != NULL);
}

static void t_a_voided_entry_and_a_loose_count_are_listed_with_their_words(ctest_t *test) {
    money_answered_cash_books answered = month_list();
    const char *text;
    CHECK(test, books_story_month());
    text = books_text(&answered, &(bool){false});
    CHECK(test, strstr(text, "2026-11-22 entry 21: out 4.30 | correction/count_reconciliation | (none) | balance 730.00 | "
                             "by Ana Petrova 2026-11-30 23:00 | correction of count 2\n") != NULL);
    CHECK(test, strstr(text, "2026-11-26 entry 23: VOIDED, was out 99.00 | expense/operations | Wrong Shop | balance "
                             "880.00 | by Ana Petrova 2026-11-30 23:00 | voided by Ana Petrova 2026-11-30 23:00: wrong "
                             "shop | note: booked by mistake\n") != NULL);
    CHECK(test, strstr(text, "2026-11-28 count 3: counted 870.00 | book 880.00 | difference -10.00 (within 10.00: till "
                             "change) | by Ana Petrova 2026-11-30 23:00\n") != NULL);
}

static void t_a_kind_filter_lists_only_those_entries_and_no_counts(ctest_t *test) {
    money_answered_cash_books answered = month_list();
    const char *text;
    size_t lines = 0;
    answered.kind = LEDGER_SHARED_KIND_EXPENSE;
    CHECK(test, books_story_month());
    text = books_text(&answered, &(bool){false});
    CHECK_EQ_STR(test, books_line(text, 0), "8 lines in the cash ledger from 2026-11-01 to 2026-11-30, entries only (kind "
                                            "expense). Amounts in EUR. Book balance before 2026-11-01: 0.00.");
    for (size_t index = 1; index <= 8; index++) lines += strstr(books_line(text, index), "expense/") != NULL ? 1u : 0u;
    CHECK_EQ_U64(test, lines, 8);
    CHECK(test, strstr(text, " count ") == NULL);
    CHECK_EQ_STR(test, books_line(text, 9), "Book balance after 2026-11-30: 870.00.");
}

static void t_filters_combine_and_are_named_in_the_first_line(ctest_t *test) {
    money_answered_cash_books answered = month_list();
    CHECK(test, books_story_month());
    answered.direction = LEDGER_SHARED_OUT;
    answered.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    CHECK_EQ_STR(test, books_line(books_text(&answered, &(bool){false}), 0),
                 "1 line in the cash ledger from 2026-11-01 to 2026-11-30, entries only (category supplies, direction out). "
                 "Amounts in EUR. Book balance before 2026-11-01: 0.00.");
    answered.kind = LEDGER_SHARED_KIND_TRANSFER;
    answered.category = LEDGER_SHARED_CATEGORY_STAFF_ADVANCE;
    answered.direction = LEDGER_SHARED_IN;
    CHECK_EQ_STR(test, books_line(books_text(&answered, &(bool){false}), 1),
                 "2026-11-13 entry 14: in 50.00 | transfer/staff_advance | Вера Иванова | balance 488.00 | by Ana Petrova "
                 "2026-11-30 23:00 | note: върнат аванс");
}

static void t_an_empty_range_says_no_lines_with_the_balance(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-11-01", "2026-11-30");
    CHECK(test, books_story_month());
    answered.kind = LEDGER_SHARED_KIND_OPENING;
    answered.direction = LEDGER_SHARED_OUT;
    CHECK(test, books_says(&answered, "No lines in the cash ledger from 2026-11-01 to 2026-11-30, entries only (kind opening, "
                                      "direction out). Book balance after 2026-11-30: 870.00 EUR.\n"));
    answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-10-01", "2026-10-31");
    CHECK(test, books_says(&answered, "No lines in the cash ledger from 2026-10-01 to 2026-10-31. Book balance after "
                                      "2026-10-31: 0.00 EUR.\n"));
    answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-11-30", "2026-11-30");
    CHECK(test, books_says(&answered, "No lines in the cash ledger from 2026-11-30 to 2026-11-30. Book balance after "
                                      "2026-11-30: 870.00 EUR.\n"));
}

static void t_the_default_range_header_is_what_the_answer_names(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-11-24", "2026-11-30");
    CHECK(test, books_story_month());
    CHECK_EQ_STR(test, books_line(books_text(&answered, &(bool){false}), 0),
                 "4 lines in the cash ledger from 2026-11-24 to 2026-11-30. Amounts in EUR. Book balance before "
                 "2026-11-24: 730.00.");
    answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-10-27", "2026-11-02");
    CHECK_EQ_STR(test, books_line(books_text(&answered, &(bool){false}), 0),
                 "3 lines in the cash ledger from 2026-10-27 to 2026-11-02. Amounts in EUR. Book balance before "
                 "2026-10-27: 0.00.");
}

static void t_the_import_lands_with_a_correction(ctest_t *test) {
    CHECK(test, books_story_imported());
    CHECK_EQ_U64(test, books_ledger()->n_entries, 4);
    CHECK_EQ_U64(test, books_ledger()->n_counts, 1);
    CHECK_EQ_I64(test, money_ledger_shared_balance(books_ledger()), 80700);
}

static void t_imported_lines_say_where_they_came_from(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-09-01", "2026-09-03");
    CHECK(test, books_story_imported());
    CHECK(test, books_says(&answered,
        "5 lines in the cash ledger from 2026-09-01 to 2026-09-03. Amounts in EUR. Book balance before 2026-09-01: 0.00.\n"
        "2026-09-01 entry 1: in 800.00 | opening/operations | Owner | balance 800.00 | imported (opening balance)\n"
        "2026-09-02 entry 2: in 20.00 | income/operations | Door | balance 820.00 | imported (row 2026-09-02 #1)\n"
        "2026-09-02 entry 3: out 12.00 | expense/materials | Hardware Shop | balance 808.00 | imported (row 2026-09-02 #2) "
        "| provisional | note: tape and cable ties\n"
        "2026-09-03 count 1: counted 807.00 | book 808.00 | difference -1.00 (within 10.00: till change) | imported (row "
        "2026-09-03 #1) | difference booked as entry 4 | note: counted twice\n"
        "2026-09-03 entry 4: out 1.00 | correction/count_reconciliation | (none) | balance 807.00 | imported | correction "
        "of count 1\n"
        "Book balance after 2026-09-03: 807.00.\n"));
}

static void t_an_empty_ledger_lists_no_lines(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-11-30", "2026-12-06");
    CHECK(test, books_open());
    CHECK(test, books_says(&answered, "No lines in the cash ledger from 2026-11-30 to 2026-12-06. Book balance after "
                                      "2026-12-06: 0.00 EUR.\n"));
}

static bool open_two_entries(void) {
    books_entry door = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 10000);
    books_entry ice = books_entry_of("2026-12-04", LEDGER_SHARED_OUT, 1500);
    door.counterparty = "Door till";
    door.note = "door cash";
    ice.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    ice.counterparty = "Ice Works";
    ice.note = "ice";
    ice.at_utc = books_local("2026-12-04", 20, 0);
    door.at_utc = ice.at_utc;
    return books_open() && books_add(&door) == 1u && books_add(&ice) == 2u;
}

static void t_a_voided_entry_stays_listed_and_counts_for_nothing(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-04", "2026-12-04");
    CHECK(test, open_two_entries());
    CHECK(test, books_void(2, "paid from the owner's pocket", BOOKS_ANA, books_local("2026-12-06", 18, 0)));
    CHECK(test, books_says(&answered,
        "2 lines in the cash ledger from 2026-12-04 to 2026-12-04. Amounts in EUR. Book balance before 2026-12-04: 0.00.\n"
        "2026-12-04 entry 1: in 100.00 | income/operations | Door till | balance 100.00 | by Ana Petrova 2026-12-04 20:00 | "
        "note: door cash\n"
        "2026-12-04 entry 2: VOIDED, was out 15.00 | expense/supplies | Ice Works | balance 100.00 | by Ana Petrova "
        "2026-12-04 20:00 | voided by Ana Petrova 2026-12-06 18:00: paid from the owner's pocket | note: ice\n"
        "Book balance after 2026-12-04: 100.00.\n"));
}

CTEST_SUITE("view_cash_books_list",
            {"the_history_holds_four_hundred_entries_and_forty_counts",
             t_the_history_holds_four_hundred_entries_and_forty_counts},
            {"the_two_nights_list_line_by_line", t_the_two_nights_list_line_by_line},
            {"every_line_of_the_month_carries_the_running_balance",
             t_every_line_of_the_month_carries_the_running_balance},
            {"the_month_lists_each_kind_with_its_own_words", t_the_month_lists_each_kind_with_its_own_words},
            {"a_voided_entry_and_a_loose_count_are_listed_with_their_words",
             t_a_voided_entry_and_a_loose_count_are_listed_with_their_words},
            {"a_kind_filter_lists_only_those_entries_and_no_counts",
             t_a_kind_filter_lists_only_those_entries_and_no_counts},
            {"filters_combine_and_are_named_in_the_first_line", t_filters_combine_and_are_named_in_the_first_line},
            {"an_empty_range_says_no_lines_with_the_balance", t_an_empty_range_says_no_lines_with_the_balance},
            {"the_default_range_header_is_what_the_answer_names", t_the_default_range_header_is_what_the_answer_names},
            {"the_import_lands_with_a_correction", t_the_import_lands_with_a_correction},
            {"imported_lines_say_where_they_came_from", t_imported_lines_say_where_they_came_from},
            {"an_empty_ledger_lists_no_lines", t_an_empty_ledger_lists_no_lines},
            {"a_voided_entry_stays_listed_and_counts_for_nothing", t_a_voided_entry_stays_listed_and_counts_for_nothing})
