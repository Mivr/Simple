#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledgertool/tests/ltstory.h"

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
static const char voided_line[] =
    "2026-12-05 entry 404: VOIDED, was out 60.00 | expense/operations | DJ Example | balance 1496.50 | by Boris Kolev "
    "2026-12-06 03:10 | voided by Ana Petrova 2026-12-06 03:40: wrong amount | note: set fee\n";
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
    "note: coins in the bar drawer not counted";
static const char correction_line[] =
    "2026-12-05 entry 407: out 4.50 | correction/count_reconciliation | (none) | balance 1849.30 | by Ana Petrova "
    "2026-12-06 03:55 | correction of count 41\n";

static char g_expected[16384];

static const char *joined(const char *const *parts, size_t n) {
    size_t at;
    g_expected[0] = 0;
    for (at = 0; at < n; at++) strcat(g_expected, parts[at]);
    return g_expected;
}

static const char *step(ltstory_step_t which, bool *is_error) {
    return ltstory_run(which, is_error);
}

static void t_the_history_holds_four_hundred_entries_and_forty_counts(ctest_t *t) {
    CHECK(t, ltstory_through(LTSTORY_HISTORY));
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_entries, 400);
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_counts, 40);
    CHECK_EQ_I64(t, ledger_balance(ltfx_ctx()->ledger), 120000);
}

static void t_an_expense_is_added_with_its_line_and_the_balance(ctest_t *t) {
    const char *const parts[] = {"Added entry 401.\n", lemons_line, "Book balance now: 1181.50 EUR.\n"};
    size_t mark;
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_HISTORY));
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, step(LTSTORY_LEMONS, &is_error), joined(parts, 3));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "entry_added text_set");
}

static void t_the_added_entry_carries_caller_time_and_note_length(ctest_t *t) {
    ledger_entry_t added;
    size_t mark;
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_HISTORY));
    mark = ltfx_log_size();
    step(LTSTORY_LEMONS, &is_error);
    memcpy(&added, ltfx_log_at(mark)->p.b, sizeof added);
    CHECK_EQ_U64(t, added.entry, 401);
    CHECK_EQ_U64(t, added.recorded_by, LTFX_ANA);
    CHECK_EQ_I64(t, added.recorded_utc, ltfx_local("2026-12-04", 19, 5));
    CHECK_EQ_I64(t, added.amount_cents, 1850);
    CHECK_EQ_U64(t, added.note_len, 28);
    CHECK_EQ_U64(t, added.flags, 0);
    CHECK_EQ_STR(t, added.counterparty, "Lemon Stall");
}

static void t_the_till_cash_of_a_final_night_is_booked(ctest_t *t) {
    const char *const parts[] = {"Booked entry 402: in 395.00 from the POS cash of night 2026-12-04 (Fri).\n",
                                 friday_line, "Book balance now: 1576.50 EUR.\n"};
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_LEMONS));
    CHECK_EQ_STR(t, step(LTSTORY_TILL_FRIDAY, &is_error), joined(parts, 3));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, ltfx_log_types(ltfx_log_size() - 4u), "other entry_added text_set text_set");
}

static void t_a_crew_payout_is_an_ordinary_entry(ctest_t *t) {
    const char *const parts[] = {"Added entry 403.\n", shift_line, "Book balance now: 1496.50 EUR.\n"};
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_TILL_FRIDAY));
    CHECK_EQ_STR(t, step(LTSTORY_BAR_SHIFT, &is_error), joined(parts, 3));
    CHECK(t, !is_error);
}

static void t_a_void_keeps_the_line_and_says_how_to_enter_it_again(ctest_t *t) {
    const char *const parts[] = {"Voided entry 404.\n", voided_line, "Book balance now: 1496.50 EUR.\n",
                                 "To enter it again with the right values, call add_cash_entry with replaces_entry_id "
                                 "404.\n"};
    size_t mark;
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_SET_FEE));
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, step(LTSTORY_VOID_FEE, &is_error), joined(parts, 4));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "entry_voided");
}

static void t_a_replacement_copies_the_voided_entry_with_a_new_amount(ctest_t *t) {
    const char *const parts[] = {"Added entry 405; it replaces voided entry 404.\n", fee_line,
                                 "Book balance now: 1426.50 EUR.\n"};
    size_t mark;
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_VOID_FEE));
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, step(LTSTORY_REPLACE_FEE, &is_error), joined(parts, 3));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "entry_added text_set");
}

static void t_a_night_not_final_is_booked_with_what_was_taken_in(ctest_t *t) {
    const char *const parts[] = {"Booked entry 406: in 427.30 from the POS cash of night 2026-12-05 (Sat).\n",
                                 "The night is not final yet: receipts taken in up to 2026-12-06 03:41; later "
                                 "receipts are not included.\n",
                                 saturday_line, "Book balance now: 1853.80 EUR.\n"};
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_REPLACE_FEE));
    CHECK_EQ_STR(t, step(LTSTORY_TILL_SATURDAY, &is_error), joined(parts, 4));
    CHECK(t, !is_error);
}

static void t_a_count_that_differs_books_the_correction(ctest_t *t) {
    const char *const parts[] = {"Recorded count 41.\n", count_line, "\n",
                                 "Booked the difference as correction entry 407: out 4.50; the book now follows the "
                                 "count.\n",
                                 "Book balance now: 1849.30 EUR.\n"};
    size_t mark;
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_TILL_SATURDAY));
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, step(LTSTORY_COUNT, &is_error), joined(parts, 5));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "count_recorded entry_added text_set");
}

static void t_the_two_nights_list_line_by_line(ctest_t *t) {
    const char *const parts[] = {
        "8 lines in the cash ledger from 2026-12-04 to 2026-12-05. Amounts in EUR. Book balance before 2026-12-04: "
        "1200.00.\n",
        lemons_line, friday_line, shift_line, replaced_line, fee_line, saturday_line, count_line, "\n",
        correction_line, "Book balance after 2026-12-05: 1849.30.\n"};
    CHECK(t, ltstory_through(LTSTORY_MORNING));
    CHECK_EQ_STR(t, ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-05\"}"),
                 joined(parts, 11));
}

static void t_the_balance_now_names_the_last_count(ctest_t *t) {
    CHECK(t, ltstory_through(LTSTORY_MORNING));
    CHECK_EQ_STR(t, ltfx_ok("get_cash_balance", "{}"),
                 "Book balance now: 1849.30 EUR; the last line is on night 2026-12-05.\n"
                 "Last count: count 41 of 2026-12-05, counted 1849.30 EUR by Ana Petrova 2026-12-06 03:55; the book "
                 "said 1853.80 before it; difference -4.50 EUR (within 10.00: till change). Booked as correction "
                 "entry 407.\n"
                 "Since then: in 0.00 EUR in 0 entries, out 0.00 EUR in 0 entries.\n");
}

static void t_the_summary_compares_till_cash_with_the_receipts(ctest_t *t) {
    CHECK(t, ltstory_through(LTSTORY_MORNING));
    CHECK_EQ_STR(t, ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-05\"}"),
                 "Cash ledger from 2026-12-04 to 2026-12-05 (2 nights). Amounts in EUR.\n"
                 "Book balance before 2026-12-04: 1200.00; after 2026-12-05: 1849.30; change +649.30.\n"
                 "In 822.30 in 2 entries; out 173.00 in 4 entries; 1 voided entry not counted.\n"
                 "in income/operations 822.30 (2 entries)\n"
                 "out expense/operations 150.00 (2 entries)\n"
                 "out expense/supplies 18.50 (1 entry)\n"
                 "out correction/count_reconciliation 4.50 (1 entry)\n"
                 "Till cash booked: 822.30 in 2 entries.\n"
                 "Counts: 1: exact 0, till change 1, recheck 0, real gap 0; differences sum -4.50; 1 booked as a "
                 "correction.\n"
                 "Till cash against the POS receipts (cash paid on the night's receipts, refunds subtracted, tips "
                 "recorded at the POS included):\n"
                 "2026-12-04 Fri | POS cash 395.00 | booked 395.00 | difference +0.00\n"
                 "2026-12-05 Sat | POS cash 429.70 | booked 427.30 | difference -2.40\n"
                 "POS cash 824.70 on 2 nights; till cash booked on those nights 822.30; difference -2.40; 0 nights "
                 "not booked.\n");
}

static void t_the_counts_list_shows_the_cash_since_the_count_before(ctest_t *t) {
    CHECK(t, ltstory_through(LTSTORY_MORNING));
    CHECK_EQ_STR(t, ltfx_ok("list_cash_counts", "{\"from_date\":\"2026-11-28\",\"to_date\":\"2026-12-05\"}"),
                 "2 counts from 2026-11-28 to 2026-12-05. Amounts in EUR.\n"
                 "2026-11-29 count 40: counted 1235.00 = 1x100 + 15x50 + 16x20 + 6x10 + 1x5 | book 1216.00 | "
                 "difference +19.00 (10.00 to 50.00: recheck the payouts and storno receipts) | by Boris Kolev "
                 "2026-11-30 04:20 | difference booked as entry 396 | since count 39: in 980.00, out 1102.00 in 9 "
                 "entries\n"
                 "2026-12-05 count 41: counted 1849.30 = 4x100 + 20x50 + 21x20 + 2x10 + 1x5 + coins 4.30 | book "
                 "1853.80 | difference -4.50 (within 10.00: till change) | by Ana Petrova 2026-12-06 03:55 | "
                 "difference booked as entry 407 | note: coins in the bar drawer not counted | since count 40: in "
                 "1022.30, out 403.50 in 9 entries (1 voided)\n");
}

static void t_a_forgotten_payout_goes_before_the_count_and_moves_it(ctest_t *t) {
    bool is_error = true;
    CHECK(t, ltstory_through(LTSTORY_MORNING));
    ltfx_set_now(ltfx_local("2026-12-07", 15, 2));
    CHECK_EQ_STR(t,
                 ltfx_call("add_cash_entry",
                           "{\"direction\":\"out\",\"amount\":6,\"counterparty\":\"Boris Kolev\",\"note\":\"card tips "
                           "paid out in cash\",\"date\":\"2026-12-05\",\"before_count\":true}",
                           &is_error),
                 "Added entry 408.\n"
                 "2026-12-05 entry 408: out 6.00 | expense/operations | Boris Kolev | balance 1847.80 | by Ana Petrova "
                 "2026-12-07 15:02 | note: card tips paid out in cash\n"
                 "Count 41 of 2026-12-05: difference now +1.50 (within 10.00: till change); it was -4.50. Its "
                 "correction entry 407 (out 4.50) still stands; void it if the difference is now explained.\n"
                 "Book balance now: 1843.30 EUR.\n");
    CHECK(t, !is_error);
}

CTEST_SUITE("ledgertool_examples",
            {"the_history_holds_four_hundred_entries_and_forty_counts",
             t_the_history_holds_four_hundred_entries_and_forty_counts},
            {"an_expense_is_added_with_its_line_and_the_balance", t_an_expense_is_added_with_its_line_and_the_balance},
            {"the_added_entry_carries_caller_time_and_note_length",
             t_the_added_entry_carries_caller_time_and_note_length},
            {"the_till_cash_of_a_final_night_is_booked", t_the_till_cash_of_a_final_night_is_booked},
            {"a_crew_payout_is_an_ordinary_entry", t_a_crew_payout_is_an_ordinary_entry},
            {"a_void_keeps_the_line_and_says_how_to_enter_it_again",
             t_a_void_keeps_the_line_and_says_how_to_enter_it_again},
            {"a_replacement_copies_the_voided_entry_with_a_new_amount",
             t_a_replacement_copies_the_voided_entry_with_a_new_amount},
            {"a_night_not_final_is_booked_with_what_was_taken_in",
             t_a_night_not_final_is_booked_with_what_was_taken_in},
            {"a_count_that_differs_books_the_correction", t_a_count_that_differs_books_the_correction},
            {"the_two_nights_list_line_by_line", t_the_two_nights_list_line_by_line},
            {"the_balance_now_names_the_last_count", t_the_balance_now_names_the_last_count},
            {"the_summary_compares_till_cash_with_the_receipts", t_the_summary_compares_till_cash_with_the_receipts},
            {"the_counts_list_shows_the_cash_since_the_count_before",
             t_the_counts_list_shows_the_cash_since_the_count_before},
            {"a_forgotten_payout_goes_before_the_count_and_moves_it",
             t_a_forgotten_payout_goes_before_the_count_and_moves_it})
