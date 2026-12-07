#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/bankbook/src/bankbook_part.h"

typedef struct bankbook_findings {
    uint16_t broken;
    uint16_t incomplete;
    uint16_t no_file;
    uint16_t closing;
} bankbook_findings;

static bool bankbook_counts_for(const books_bankbook_statement_set *statement, uint8_t account) {
    return statement->account == account && statement->void_reason == 0u;
}

static bool bankbook_day_covered(const bankbook_book *book, uint8_t account, int32_t day) {
    uint32_t used = bankbook_statements_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_statement_set *statement = &book->statements[place];
        if (bankbook_counts_for(statement, account) && statement->from_day <= day && day <= statement->to_day) {
            return true;
        }
    }
    return false;
}

static void bankbook_count_days(const bankbook_book *book, uint8_t account, bankbook_coverage *report) {
    for (int32_t day = report->needed_from; day <= report->needed_to; day++) {
        if (bankbook_day_covered(book, account, day)) {
            report->covered_days++;
        } else if (report->first_gap_day == 0) {
            report->first_gap_day = day;
        }
    }
}

static bool bankbook_balance_broken(const bankbook_book *book, const books_bankbook_statement_set *statement) {
    uint32_t used = bankbook_statements_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_statement_set *before = &book->statements[place];
        if (!bankbook_counts_for(before, statement->account)) continue;
        if ((int64_t)before->to_day + 1 != statement->from_day) continue;
        if (before->closing_cents != statement->opening_cents) return true;
    }
    return false;
}

static bool bankbook_earlier(const bankbook_book *book, uint16_t left, uint16_t right) {
    int32_t left_from, right_from;
    if (right == 0u) return true;
    left_from = book->statements[left - 1u].from_day;
    right_from = book->statements[right - 1u].from_day;
    return left_from < right_from || (left_from == right_from && left < right);
}

static void bankbook_keep_first(const bankbook_book *book, uint16_t *kept, uint16_t statement, bool found) {
    if (found && bankbook_earlier(book, statement, *kept)) *kept = statement;
}

static void bankbook_judge(const bankbook_book *book, uint16_t statement, const bankbook_coverage *report,
                           bankbook_findings *findings) {
    const books_bankbook_statement_set *held = &book->statements[statement - 1u];
    uint32_t lines = 0;
    int64_t sum = 0;
    bool covers_end = held->from_day <= report->needed_to && report->needed_to <= held->to_day;
    bankbook_keep_first(book, &findings->broken, statement, bankbook_balance_broken(book, held));
    bankbook_keep_first(book, &findings->incomplete, statement, !bankbook_statement_done(book, statement, &lines, &sum));
    bankbook_keep_first(book, &findings->no_file, statement, held->file == 0u);
    if (covers_end && (findings->closing == 0u || bankbook_earlier(book, findings->closing, statement))) {
        findings->closing = statement;
    }
}

static void bankbook_find_problems(const bankbook_book *book, uint8_t account, bankbook_coverage *report) {
    bankbook_findings findings = {0, 0, 0, 0};
    uint32_t used = bankbook_statements_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_statement_set *statement = &book->statements[place];
        if (!bankbook_counts_for(statement, account)) continue;
        if (statement->to_day < report->needed_from || statement->from_day > report->needed_to) continue;
        bankbook_judge(book, (uint16_t)(place + 1u), report, &findings);
    }
    if (findings.broken != 0u) report->balance_break_day = book->statements[findings.broken - 1u].from_day;
    report->incomplete_statement = findings.incomplete;
    report->no_file_statement = findings.no_file;
    if (findings.closing != 0u) report->closing_cents = book->statements[findings.closing - 1u].closing_cents;
}

static bool bankbook_needed_days(const books_bankbook_account_set *account, int32_t month_first,
                                 bankbook_coverage *report) {
    int32_t month_last = eutime_month_next(month_first) - 1;
    int32_t from_day = account->opened_day > month_first ? account->opened_day : month_first;
    int32_t to_day = month_last;
    if (account->closed_day != 0 && account->closed_day < to_day) to_day = account->closed_day;
    if (from_day > to_day) return false;
    report->needed_from = from_day;
    report->needed_to = to_day;
    return true;
}

bool bankbook_coverage_of(const bankbook_book *book, uint8_t account, int32_t month_day, bankbook_coverage *report) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    int32_t month_first = eutime_month_first(month_day);
    if (report == NULL) return false;
    memset(report, 0, sizeof *report);
    if (held == NULL || month_first == 0) return false;
    if (!bankbook_needed_days(held, month_first, report)) {
        report->clean = 1;
        return false;
    }
    bankbook_count_days(book, account, report);
    bankbook_find_problems(book, account, report);
    report->clean = report->first_gap_day == 0 && report->balance_break_day == 0 && report->incomplete_statement == 0u &&
              report->no_file_statement == 0u;
    report->closed_not_zero = held->closed_day != 0 && eutime_month_first(held->closed_day) == month_first &&
                           report->closing_cents != 0;
    return true;
}
