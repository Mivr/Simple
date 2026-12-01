#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/bankbook/src/bankbook_internal.h"

typedef struct {
    uint16_t broken;
    uint16_t incomplete;
    uint16_t no_file;
    uint16_t closing;
} bankbook_findings_t;

static bool counts_for(const bankbook_statement_t *statement, uint8_t account) {
    return statement->account == account && statement->void_reason == 0;
}

static bool day_covered(const bankbook_slice_t *slice, uint8_t account, int32_t day) {
    uint32_t used = bankbook_statements_used(slice), position;
    for (position = 0; position < used; position++) {
        const bankbook_statement_t *statement = &slice->statements[position];
        if (counts_for(statement, account) && statement->from_day <= day && day <= statement->to_day) return true;
    }
    return false;
}

static void count_days(const bankbook_slice_t *slice, uint8_t account, bankbook_coverage_t *out) {
    int32_t day;
    for (day = out->needed_from; day <= out->needed_to; day++) {
        if (day_covered(slice, account, day)) {
            out->covered_days++;
        } else if (out->first_gap_day == 0) {
            out->first_gap_day = day;
        }
    }
}

static bool balance_broken(const bankbook_slice_t *slice, const bankbook_statement_t *statement) {
    uint32_t used = bankbook_statements_used(slice), position;
    for (position = 0; position < used; position++) {
        const bankbook_statement_t *before = &slice->statements[position];
        if (!counts_for(before, statement->account) || before->to_day != statement->from_day - 1) continue;
        if (before->closing_cents != statement->opening_cents) return true;
    }
    return false;
}

static bool earlier(const bankbook_slice_t *slice, uint16_t left, uint16_t right) {
    int32_t left_from, right_from;
    if (right == 0) return true;
    left_from = slice->statements[left - 1u].from_day;
    right_from = slice->statements[right - 1u].from_day;
    return left_from < right_from || (left_from == right_from && left < right);
}

static void keep_first(const bankbook_slice_t *slice, uint16_t *kept, uint16_t statement, bool found) {
    if (found && earlier(slice, statement, *kept)) *kept = statement;
}

static void judge(const bankbook_slice_t *slice, uint16_t statement, const bankbook_coverage_t *out,
                  bankbook_findings_t *findings) {
    const bankbook_statement_t *held = &slice->statements[statement - 1u];
    uint32_t lines = 0;
    int64_t sum = 0;
    bool covers_end = held->from_day <= out->needed_to && out->needed_to <= held->to_day;
    keep_first(slice, &findings->broken, statement, balance_broken(slice, held));
    keep_first(slice, &findings->incomplete, statement, !bankbook_statement_done(slice, statement, &lines, &sum));
    keep_first(slice, &findings->no_file, statement, held->file == 0);
    if (covers_end && (findings->closing == 0 || earlier(slice, findings->closing, statement))) {
        findings->closing = statement;
    }
}

static void find_problems(const bankbook_slice_t *slice, uint8_t account, bankbook_coverage_t *out) {
    bankbook_findings_t findings;
    uint32_t used = bankbook_statements_used(slice), position;
    memset(&findings, 0, sizeof findings);
    for (position = 0; position < used; position++) {
        const bankbook_statement_t *statement = &slice->statements[position];
        if (!counts_for(statement, account)) continue;
        if (statement->to_day < out->needed_from || statement->from_day > out->needed_to) continue;
        judge(slice, (uint16_t)(position + 1u), out, &findings);
    }
    if (findings.broken != 0) out->balance_break_day = slice->statements[findings.broken - 1u].from_day;
    out->incomplete_statement = findings.incomplete;
    out->no_file_statement = findings.no_file;
    if (findings.closing != 0) out->closing_cents = slice->statements[findings.closing - 1u].closing_cents;
}

static bool needed_days(const bankbook_account_t *account, int32_t month_first, bankbook_coverage_t *out) {
    int32_t month_last = eutime_month_next(month_first) - 1;
    int32_t from_day = account->opened_day > month_first ? account->opened_day : month_first;
    int32_t to_day = month_last;
    if (account->closed_day != 0 && account->closed_day < to_day) to_day = account->closed_day;
    if (from_day > to_day) return false;
    out->needed_from = from_day;
    out->needed_to = to_day;
    return true;
}

bool bankbook_coverage(const bankbook_slice_t *slice, uint8_t account, int32_t month_day, bankbook_coverage_t *out) {
    const bankbook_account_t *held = bankbook_account(slice, account);
    int32_t month_first = eutime_month_first(month_day);
    if (out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (held == NULL || month_first == 0) return false;
    if (!needed_days(held, month_first, out)) {
        out->ok = 1;
        return false;
    }
    count_days(slice, account, out);
    find_problems(slice, account, out);
    out->ok = out->first_gap_day == 0 && out->balance_break_day == 0 && out->incomplete_statement == 0 &&
              out->no_file_statement == 0;
    out->closed_not_zero = held->closed_day != 0 && eutime_month_first(held->closed_day) == month_first &&
                           out->closing_cents != 0;
    return true;
}
