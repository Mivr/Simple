#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_status/tests/view_status_bench.h"

typedef struct gap_case {
    uint8_t item;
    uint8_t state;
    uint8_t code;
    uint32_t subject;
    const char *day;
    uint32_t count;
    int64_t amount_cents;
    const char *expected;
} gap_case;

static const gap_case statement_gaps[] = {
    {1, MONTHCHECK_OPEN, MONTHCHECK_CODE_STATEMENT_GAP, 1, "2026-11-01", 0, 0,
     "1 statements: open (target 2026-12-03). wallet-eur: no statement from 2026-11-01; the reader submits it with "
     "books.submit_statement."},
    {1, MONTHCHECK_OPEN, MONTHCHECK_CODE_BALANCE_BREAK, 2, "2026-11-15", 0, 0,
     "1 statements: open (target 2026-12-03). leva: balance does not chain at 2026-11-15; see books.accounts."},
    {1, MONTHCHECK_OPEN, MONTHCHECK_CODE_STATEMENT_INCOMPLETE, 1, "2026-11-01", 7, 0,
     "1 statements: open (target 2026-12-03). wallet-eur: statement 7 incomplete; the reader submits its lines with "
     "books.submit_lines."},
    {1, MONTHCHECK_OPEN, MONTHCHECK_CODE_STATEMENT_NO_FILE, 1, "2026-11-01", 9, 0,
     "1 statements: open (target 2026-12-03). wallet-eur: statement 9 has no file; use books.submit_statement with "
     "statement_id 9 and file_id."},
    {1, MONTHCHECK_OPEN, MONTHCHECK_CODE_CLOSED_NOT_ZERO, 2, "2026-11-01", 0, 195583,
     "1 statements: open (target 2026-12-03). leva: closed with 1955.83 BGN (1000.00 EUR), not 0.00; see books.accounts."},
    {1, MONTHCHECK_OPEN, MONTHCHECK_CODE_CLOSED_NOT_ZERO, 1, "2026-11-01", 0, -1250,
     "1 statements: open (target 2026-12-03). wallet-eur: closed with -12.50 EUR, not 0.00; see books.accounts."},
    {1, MONTHCHECK_OPEN, MONTHCHECK_CODE_CLOSED_NOT_ZERO, 9, "2026-11-01", 0, 5,
     "1 statements: open (target 2026-12-03). account 9: closed with 0.05 EUR, not 0.00; see books.accounts."},
};

static const gap_case device_gaps[] = {
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_REPORT_MISSING, 1, "2026-11-01", 6, 0,
     "2 fiscal: open (target 2026-12-03). bar-1: no payments Z sum yet."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_REPORT_MISSING, 1, "2026-11-01", 9, 0,
     "2 fiscal: open (target 2026-12-03). bar-1: no vat printed report yet."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_REPORT_NO_FILE, 1, "2026-11-01", 2, 0,
     "2 fiscal: open (target 2026-12-03). bar-1: the vat report has no scan; give file_id with submit_fiscal_report."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_REPORT_NO_FILE, 2, "2026-11-01", 1, 0,
     "2 fiscal: open (target 2026-12-03). door-1: the payments report has no scan; give file_id with "
     "submit_fiscal_report."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_VAT_NOT_ADDING_UP, 2, "2026-11-01", 0, 0,
     "2 fiscal: open (target 2026-12-03). door-1: the groups' VAT does not add up to the total VAT."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_Z_GAP, 2, "2026-11-01", 220, 0,
     "2 fiscal: open (target 2026-12-03). door-1: Z numbers do not continue from 220."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_PRINTED_DIFFERS, 1, "2026-11-01", 0, 1250,
     "2 fiscal: open (target 2026-12-03). bar-1: a printed report differs from the Z sum by 12.50 EUR."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_PRINTED_DIFFERS, 7, "2026-11-01", 0, 1250,
     "2 fiscal: open (target 2026-12-03). device 7: a printed report differs from the Z sum by 12.50 EUR."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_RECEIPTS_DIFFER, 2, "2026-11-01", 0, -300,
     "2 fiscal: open (target 2026-12-03). bar: the reports differ from the receipts by -3.00 EUR; see fiscal."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_RECEIPTS_DIFFER, 1, "2026-11-01", 0, 300,
     "2 fiscal: open (target 2026-12-03). door: the reports differ from the receipts by 3.00 EUR; see fiscal."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_RECEIPTS_DIFFER, 3, "2026-11-01", 0, 300,
     "2 fiscal: open (target 2026-12-03). other: the reports differ from the receipts by 3.00 EUR; see fiscal."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_RECEIPTS_DIFFER, 4000, "2026-11-01", 0, 300,
     "2 fiscal: open (target 2026-12-03). other: the reports differ from the receipts by 3.00 EUR; see fiscal."},
};

static const gap_case money_gaps[] = {
    {3, MONTHCHECK_OPEN, MONTHCHECK_CODE_FILES_WAITING, 12, "2026-11-01", 4, 0,
     "3 invoices: open (target 2026-12-03). 4 files not read yet; first 12. Use invoices.list_files."},
    {3, MONTHCHECK_OPEN, MONTHCHECK_CODE_FIELDS_TO_CHECK, 8, "2026-11-01", 3, 0,
     "3 invoices: open (target 2026-12-03). 3 invoices with fields to check; first 8. Use invoices.list_files."},
    {4, MONTHCHECK_OPEN, MONTHCHECK_CODE_LINES_UNMATCHED, 31, "2026-11-01", 2, 4500,
     "4 bank_matched: open (target 2026-12-03). 2 lines, 45.00 EUR unmatched; first line 31. Use books.suggest."},
    {4, MONTHCHECK_OPEN, MONTHCHECK_CODE_MATCH_UNBALANCED, 5, "2026-11-01", 1, 0,
     "4 bank_matched: open (target 2026-12-03). 1 unbalanced matches; first match 5. Dissolve it with books.unmatch or "
     "complete it with books.match."},
    {5, MONTHCHECK_OPEN, MONTHCHECK_CODE_CASH_UNMATCHED, 70, "2026-11-01", 3, 10000,
     "5 cash: open (target 2026-12-03). 3 entries taken out, 100.00 EUR not explained; first entry 70. Use books.suggest "
     "with source cash."},
};

static const gap_case shift_gaps[] = {
    {5, MONTHCHECK_OPEN, MONTHCHECK_CODE_NO_COUNT, 0, "2026-11-30", 0, 0,
     "5 cash: open (target 2026-12-03). No count on or after 2026-11-30; use cash.count."},
    {6, MONTHCHECK_OPEN, MONTHCHECK_CODE_NIGHT_UNSTAFFED, 0, "2026-11-12", 0, 0,
     "6 shifts: open (target 2026-12-03). Night 2026-11-12 has receipts and no shift with a person."},
    {6, MONTHCHECK_OPEN, MONTHCHECK_CODE_TIMES_NOT_FIXED, 0, "2026-11-03", 2, 0,
     "6 shifts: open (target 2026-12-03). 2 shifts without fixed times; first on night 2026-11-03. Use shifts.list."},
    {6, MONTHCHECK_OPEN, MONTHCHECK_CODE_UNSEEN_NIGHTS, 1, "2026-11-01", 0, 0,
     "6 shifts: open (target 2026-12-03). A fiscal device outside the mirror was in use (bar-1); check its nights, then "
     "waive with a note."},
    {6, MONTHCHECK_OPEN, 99, 2, "2026-11-01", 0, 0,
     "6 shifts: open (target 2026-12-03). A fiscal device outside the mirror was in use (door-1); check its nights, then "
     "waive with a note."},
    {1, MONTHCHECK_OPEN, MONTHCHECK_CODE_NO_ACCOUNT, 0, "2026-11-01", 0, 0,
     "1 statements: open (target 2026-12-03). No bank account is registered for 2026-11; use books.set_account."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_NO_DEVICE, 0, "2026-11-01", 0, 0,
     "2 fiscal: open (target 2026-12-03). No fiscal device is registered for 2026-11; use monthend.set_device."},
    {6, MONTHCHECK_OPEN, MONTHCHECK_CODE_NO_SHIFT, 0, "2026-11-01", 0, 0,
     "6 shifts: open (target 2026-12-03). No shift with a person is recorded for 2026-11; use shifts.assign."},
};

static const gap_case state_lines[] = {
    {1, MONTHCHECK_NOT_YET, MONTHCHECK_CODE_STATEMENT_GAP, 1, "2026-11-01", 0, 0,
     "1 statements: not yet (target 2026-12-03). wallet-eur: no statement from 2026-11-01; the reader submits it with "
     "books.submit_statement."},
    {3, MONTHCHECK_DONE, MONTHCHECK_CODE_FILES_WAITING, 12, "2026-11-01", 4, 0, "3 invoices: done."},
    {3, MONTHCHECK_WAIVED, MONTHCHECK_CODE_FILES_WAITING, 12, "2026-11-01", 4, 0, "3 invoices: waived."},
    {7, MONTHCHECK_OPEN, MONTHCHECK_CODE_NOT_CONFIRMED, 0, "2026-11-01", 0, 0,
     "7 paper_invoices_scanned: open (target 2026-12-03). Confirm when every paper invoice of 2026-11 is scanned."},
    {8, MONTHCHECK_OPEN, MONTHCHECK_CODE_NOT_CONFIRMED, 0, "2026-11-01", 0, 0,
     "8 undocumented_reviewed: open (target 2026-12-03). Review with pnl view real, then confirm."},
    {2, MONTHCHECK_OPEN, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "2 fiscal: open (target 2026-12-03)."},
    {1, MONTHCHECK_UNKNOWN, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "1 statements: unknown (bankbook not available)."},
    {2, MONTHCHECK_UNKNOWN, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "2 fiscal: unknown (fiscal not available)."},
    {3, MONTHCHECK_UNKNOWN, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "3 invoices: unknown (invoices not available)."},
    {4, MONTHCHECK_UNKNOWN, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "4 bank_matched: unknown (recon not available)."},
    {5, MONTHCHECK_UNKNOWN, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "5 cash: unknown (recon not available)."},
    {6, MONTHCHECK_UNKNOWN, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "6 shifts: unknown (shifts not available)."},
    {8, MONTHCHECK_UNKNOWN, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0,
     "8 undocumented_reviewed: unknown (monthend not available)."},
    {4, MONTHCHECK_BEFORE_BOOKS, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "4 bank_matched: before the books."},
    {4, 0, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "4 bank_matched: open."},
    {4, 77, MONTHCHECK_CODE_NONE, 0, "2026-11-01", 0, 0, "4 bank_matched: open."},
};

static bool world(void) {
    status_account_seed wallet = {.label = "wallet-eur", .opened = "2026-10-01", .currency = STATUS_EUR};
    status_account_seed leva = {.label = "leva", .opened = "2026-10-01", .currency = STATUS_BGN};
    status_device_seed bar = {.label = "bar-1", .from = "2026-01-01", .register_kind = BOOKS_REGISTER_BAR};
    status_device_seed door = {.label = "door-1", .from = "2026-01-01", .register_kind = BOOKS_REGISTER_DOOR};
    if (!status_open()) return false;
    status_set_now("2026-12-06", 36000);
    return status_account(&wallet) == 1 && status_account(&leva) == 2 && status_device(&bar) == 1 && status_device(&door) == 2;
}

static monthcheck_list list_for(const gap_case *held) {
    monthcheck_list list;
    memset(&list, 0, sizeof list);
    list.month_day = status_day("2026-11-01");
    list.close_from_day = status_day("2026-12-08");
    for (uint32_t index = 0; index < MONTHCHECK_ITEMS; index++) list.items[index].state = MONTHCHECK_DONE;
    list.items[held->item - 1u] = (monthcheck_item){.state = held->state, .code = held->code, .subject = held->subject,
                                                   .day = status_day(held->day), .count = held->count,
                                                   .amount_cents = held->amount_cents,
                                                   .target_day = status_day("2026-12-03")};
    return list;
}

static const char *row_of_case(const books_answered *answered, const gap_case *held) {
    monthcheck_list list = list_for(held);
    return status_row(status_inject(answered, &list, ""), held->item);
}

static void run_cases(ctest_t *test, const books_answered *answered, const gap_case *cases, size_t count) {
    for (size_t place = 0; place < count; place++) {
        CHECK_EQ_STR(test, row_of_case(answered, &cases[place]), cases[place].expected);
    }
}

static void t_a_statement_gap_names_its_account(ctest_t *test) {
    books_answered answered;
    CHECK(test, world());
    answered = status_read("2026-11-01");
    run_cases(test, &answered, statement_gaps, sizeof statement_gaps / sizeof statement_gaps[0]);
}

static void t_a_device_gap_names_its_device(ctest_t *test) {
    books_answered answered;
    CHECK(test, world());
    answered = status_read("2026-11-01");
    run_cases(test, &answered, device_gaps, sizeof device_gaps / sizeof device_gaps[0]);
}

static void t_a_money_gap_counts_and_names_the_first(ctest_t *test) {
    books_answered answered;
    CHECK(test, world());
    answered = status_read("2026-11-01");
    run_cases(test, &answered, money_gaps, sizeof money_gaps / sizeof money_gaps[0]);
}

static void t_a_shift_or_setup_gap_reads_as_the_old_tool_did(ctest_t *test) {
    books_answered answered;
    CHECK(test, world());
    answered = status_read("2026-11-01");
    run_cases(test, &answered, shift_gaps, sizeof shift_gaps / sizeof shift_gaps[0]);
}

static void t_every_state_word_and_waiting_hint_is_spelled(ctest_t *test) {
    books_answered answered;
    CHECK(test, world());
    answered = status_read("2026-11-01");
    run_cases(test, &answered, state_lines, sizeof state_lines / sizeof state_lines[0]);
}

CTEST_SUITE("view_status_gap", {"a_statement_gap_names_its_account", t_a_statement_gap_names_its_account},
            {"a_device_gap_names_its_device", t_a_device_gap_names_its_device},
            {"a_money_gap_counts_and_names_the_first", t_a_money_gap_counts_and_names_the_first},
            {"a_shift_or_setup_gap_reads_as_the_old_tool_did", t_a_shift_or_setup_gap_reads_as_the_old_tool_did},
            {"every_state_word_and_waiting_hint_is_spelled", t_every_state_word_and_waiting_hint_is_spelled})
