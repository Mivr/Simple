#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_CASH_ENTRY,
    VOID = MONEY_TOOL_VOID_CASH_ENTRY,
    COUNT = MONEY_TOOL_RECORD_CASH_COUNT,
    TILL = MONEY_TOOL_BOOK_TILL_CASH,
    HISTORY_ENTRIES = 400,
    HISTORY_COUNTS = 40
};

typedef enum story_step { STEP_HISTORY, STEP_LEMONS, STEP_FRIDAY, STEP_PAYOUT, STEP_FEE, STEP_VOID, STEP_REPLACE, STEP_SATURDAY,
               STEP_COUNT } story_step;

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

static char expected[16384];

static const char *joined(const char *const *parts, size_t count) {
    expected[0] = 0;
    for (size_t index = 0; index < count; index++) strcat(expected, parts[index]);
    return expected;
}

static bool history(void) {
    cwb_entry entry = cwb_plain("2026-12-01", LEDGER_SHARED_IN, 300);
    if (!cwb_open()) return false;
    entry.counterparty = "Door till";
    entry.note = "door cash";
    for (size_t index = 0; index < HISTORY_ENTRIES; index++) {
        if (cwb_stage_entry(&entry) != index + 1u) return false;
    }
    for (size_t index = 0; index < HISTORY_COUNTS; index++) {
        if (cwb_stage_count("2026-12-03", 120000, true) != index + 1u) return false;
    }
    return cwb_publish();
}

static const char *run_lemons(bool *is_error) {
    cwb_now(cwb_local("2026-12-04", 19, 5));
    return cwb_call(ADD, "{\"direction\":\"out\",\"amount\":18.5,\"counterparty\":\"Lemon Stall\",\"note\":\"lemons "
                         "and limes for the bar\",\"category\":\"supplies\",\"date\":\"2026-12-04\"}", is_error);
}

static const char *run_friday(bool *is_error) {
    cwb_receipt regular = {MONEY_RECEIPT_SALE, 450, 0};
    cwb_receipt last = {MONEY_RECEIPT_SALE, 350, 0};
    cwb_now(cwb_local("2026-12-05", 12, 30));
    if (!cwb_receipts(100, 87, "2026-12-04", &regular) || !cwb_receipts(300, 1, "2026-12-04", &last)) return NULL;
    if (!cwb_taken(cwb_local("2026-12-05", 12, 0))) return NULL;
    return cwb_call(TILL, "{\"date\":\"2026-12-04\"}", is_error);
}

static const char *run_payout(bool *is_error) {
    cwb_now(cwb_local("2026-12-05", 12, 34));
    return cwb_call(ADD, "{\"direction\":\"out\",\"amount\":80,\"counterparty\":\"Boris Kolev\",\"note\":\"bar shift, "
                         "paid in cash\",\"date\":\"2026-12-04\"}", is_error);
}

static const char *run_fee(bool *is_error) {
    const char *text = NULL;
    cwb_now(cwb_local("2026-12-06", 3, 10));
    cwb_caller(CWB_BORIS);
    text = cwb_call(ADD, "{\"direction\":\"out\",\"amount\":60,\"counterparty\":\"DJ Example\",\"note\":\"set fee\","
                         "\"date\":\"2026-12-05\"}", is_error);
    cwb_caller(CWB_ANA);
    return text;
}

static const char *run_void(bool *is_error) {
    cwb_now(cwb_local("2026-12-06", 3, 40));
    return cwb_call(VOID, "{\"entry_id\":404,\"reason\":\"wrong amount\"}", is_error);
}

static const char *run_replace(bool *is_error) {
    cwb_now(cwb_local("2026-12-06", 3, 41));
    return cwb_call(ADD, "{\"replaces_entry_id\":404,\"amount\":70}", is_error);
}

static const char *run_saturday(bool *is_error) {
    cwb_receipt regular = {MONEY_RECEIPT_SALE, 440, 0};
    cwb_receipt last = {MONEY_RECEIPT_SALE, 490, 0};
    cwb_now(cwb_local("2026-12-06", 3, 50));
    if (!cwb_receipts(1000, 96, "2026-12-05", &regular) || !cwb_receipts(2000, 1, "2026-12-05", &last)) return NULL;
    if (!cwb_taken(cwb_local("2026-12-06", 3, 41))) return NULL;
    return cwb_call(TILL, "{\"date\":\"2026-12-05\"}", is_error);
}

static const char *run_count(bool *is_error) {
    cwb_now(cwb_local("2026-12-06", 3, 55));
    return cwb_call(COUNT, "{\"pieces\":{\"100\":4,\"50\":20,\"20\":21,\"10\":2,\"5\":1},\"coins\":4.3,\"note\":\"coins in "
                           "the bar drawer not counted\"}", is_error);
}

static const char *run_step(story_step step, bool *is_error) {
    switch (step) {
        case STEP_LEMONS: return run_lemons(is_error);
        case STEP_FRIDAY: return run_friday(is_error);
        case STEP_PAYOUT: return run_payout(is_error);
        case STEP_FEE: return run_fee(is_error);
        case STEP_VOID: return run_void(is_error);
        case STEP_REPLACE: return run_replace(is_error);
        case STEP_SATURDAY: return run_saturday(is_error);
        case STEP_COUNT: return run_count(is_error);
        default: return NULL;
    }
}

static bool through(story_step last) {
    bool is_error = true;
    if (!history()) return false;
    for (story_step step = STEP_LEMONS; step <= last; step++) {
        if (run_step(step, &is_error) == NULL || is_error) return false;
    }
    return true;
}

static void t_the_history_holds_four_hundred_entries_and_forty_counts(ctest_t *test) {
    CHECK(test, history());
    CHECK_EQ_U64(test, cwb_ledger()->n_entries, 400);
    CHECK_EQ_U64(test, cwb_ledger()->n_counts, 40);
    CHECK_EQ_I64(test, money_ledger_shared_balance(cwb_ledger()), 120000);
}

static void t_an_expense_is_added_with_its_line_and_the_balance(ctest_t *test) {
    const char *const parts[] = {"Added entry 401.\n", lemons_line, "Book balance now: 1181.50 EUR.\n"};
    bool is_error = true;
    CHECK(test, through(STEP_HISTORY));
    CHECK_EQ_STR(test, run_lemons(&is_error), joined(parts, 3));
    CHECK(test, !is_error);
}

static void t_the_added_entry_carries_caller_time_and_note_length(ctest_t *test) {
    const money_ledger_shared_ledger *ledger = NULL;
    bool is_error = true;
    CHECK(test, through(STEP_HISTORY) && run_lemons(&is_error) != NULL);
    ledger = cwb_ledger();
    CHECK_EQ_U64(test, ledger->n_entries, 401);
    CHECK_EQ_U64(test, ledger->entries[400].recorded_by, CWB_ANA);
    CHECK_EQ_I64(test, ledger->entries[400].recorded_utc, cwb_local("2026-12-04", 19, 5));
    CHECK_EQ_I64(test, ledger->entries[400].amount_cents, 1850);
    CHECK_EQ_U64(test, money_ledger_shared_note_len(ledger, 401), 28);
    CHECK_EQ_U64(test, ledger->entries[400].flags, 0);
    CHECK_EQ_U64(test, money_ledger_shared_counterparty(ledger, 401).len, 11);
    CHECK(test, memcmp(money_ledger_shared_counterparty(ledger, 401).ptr, "Lemon Stall", 11) == 0);
}

static void t_the_till_cash_of_a_final_night_is_booked(ctest_t *test) {
    const char *const parts[] = {"Booked entry 402: in 395.00 from the POS cash of night 2026-12-04 (Fri).\n",
                                 friday_line, "Book balance now: 1576.50 EUR.\n"};
    bool is_error = true;
    CHECK(test, through(STEP_LEMONS));
    CHECK_EQ_STR(test, run_friday(&is_error), joined(parts, 3));
    CHECK(test, !is_error);
}

static void t_a_crew_payout_is_an_ordinary_entry(ctest_t *test) {
    const char *const parts[] = {"Added entry 403.\n", shift_line, "Book balance now: 1496.50 EUR.\n"};
    bool is_error = true;
    CHECK(test, through(STEP_FRIDAY));
    CHECK_EQ_STR(test, run_payout(&is_error), joined(parts, 3));
    CHECK(test, !is_error);
}

static void t_a_void_keeps_the_line_and_says_how_to_enter_it_again(ctest_t *test) {
    const char *const parts[] = {"Voided entry 404.\n", voided_line, "Book balance now: 1496.50 EUR.\n",
                                 "To enter it again with the right values, call add_cash_entry with replaces_entry_id "
                                 "404.\n"};
    bool is_error = true;
    CHECK(test, through(STEP_FEE));
    CHECK_EQ_STR(test, run_void(&is_error), joined(parts, 4));
    CHECK(test, !is_error);
}

static void t_a_replacement_copies_the_voided_entry_with_a_new_amount(ctest_t *test) {
    const char *const parts[] = {"Added entry 405; it replaces voided entry 404.\n", fee_line,
                                 "Book balance now: 1426.50 EUR.\n"};
    bool is_error = true;
    CHECK(test, through(STEP_VOID));
    CHECK_EQ_STR(test, run_replace(&is_error), joined(parts, 3));
    CHECK(test, !is_error);
}

static void t_a_night_not_final_is_booked_with_what_was_taken_in(ctest_t *test) {
    const char *const parts[] = {"Booked entry 406: in 427.30 from the POS cash of night 2026-12-05 (Sat).\n",
                                 "The night is not final yet: receipts taken in up to 2026-12-06 03:41; later "
                                 "receipts are not included.\n",
                                 saturday_line, "Book balance now: 1853.80 EUR.\n"};
    bool is_error = true;
    CHECK(test, through(STEP_REPLACE));
    CHECK_EQ_STR(test, run_saturday(&is_error), joined(parts, 4));
    CHECK(test, !is_error);
}

static void t_a_count_that_differs_books_the_correction(ctest_t *test) {
    const char *const parts[] = {"Recorded count 41.\n", count_line, "\n",
                                 "Booked the difference as correction entry 407: out 4.50; the book now follows the "
                                 "count.\n",
                                 "Book balance now: 1849.30 EUR.\n"};
    bool is_error = true;
    CHECK(test, through(STEP_SATURDAY));
    CHECK_EQ_STR(test, run_count(&is_error), joined(parts, 5));
    CHECK(test, !is_error);
}

static void t_a_forgotten_payout_goes_before_the_count_and_moves_it(ctest_t *test) {
    bool is_error = true;
    CHECK(test, through(STEP_COUNT));
    cwb_now(cwb_local("2026-12-07", 15, 2));
    CHECK_EQ_STR(test, cwb_call(ADD, "{\"direction\":\"out\",\"amount\":6,\"counterparty\":\"Boris Kolev\",\"note\":"
                                     "\"card tips paid out in cash\",\"date\":\"2026-12-05\",\"before_count\":true}",
                                &is_error),
                 "Added entry 408.\n"
                 "2026-12-05 entry 408: out 6.00 | expense/operations | Boris Kolev | balance 1847.80 | by Ana Petrova "
                 "2026-12-07 15:02 | note: card tips paid out in cash\n"
                 "Count 41 of 2026-12-05: difference now +1.50 (within 10.00: till change); it was -4.50. Its "
                 "correction entry 407 (out 4.50) still stands; void it if the difference is now explained.\n"
                 "Book balance now: 1843.30 EUR.\n");
    CHECK(test, !is_error);
}

CTEST_SUITE("view_cash_write_examples",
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
            {"a_night_not_final_is_booked_with_what_was_taken_in", t_a_night_not_final_is_booked_with_what_was_taken_in},
            {"a_count_that_differs_books_the_correction", t_a_count_that_differs_books_the_correction},
            {"a_forgotten_payout_goes_before_the_count_and_moves_it",
             t_a_forgotten_payout_goes_before_the_count_and_moves_it})
