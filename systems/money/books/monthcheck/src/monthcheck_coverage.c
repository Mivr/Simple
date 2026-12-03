#include <stdint.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

typedef struct {
    uint32_t broken;
    uint32_t incomplete;
    uint32_t no_file;
    uint32_t closing;
} monthcheck_findings;

bool monthcheck_active(const monthcheck_bank *bank, uint32_t account, int32_t from_day, int32_t to_day) {
    const monthcheck_account *held = monthcheck_account_of(bank, account);
    if (held == NULL || from_day > to_day || to_day < held->opened_day) return false;
    return held->closed_day == 0 || from_day <= held->closed_day;
}

static bool counts_for(const monthcheck_statement *statement, uint32_t account) {
    return statement->account == account && statement->void_reason == 0;
}

static bool day_covered(const monthcheck_bank *bank, uint32_t account, int32_t day) {
    uint32_t used = monthcheck_statements_used(bank);
    for (uint32_t position = 0; position < used; position++) {
        const monthcheck_statement *statement = &bank->statements[position];
        if (counts_for(statement, account) && statement->from_day <= day && day <= statement->to_day) return true;
    }
    return false;
}

static bool balance_broken(const monthcheck_bank *bank, const monthcheck_statement *statement) {
    uint32_t used = monthcheck_statements_used(bank);
    for (uint32_t position = 0; position < used; position++) {
        const monthcheck_statement *before = &bank->statements[position];
        if (!counts_for(before, statement->account) || (int64_t)before->to_day != (int64_t)statement->from_day - 1) {
            continue;
        }
        if (before->closing_cents != statement->opening_cents) return true;
    }
    return false;
}

static bool statement_done(const monthcheck_bank *bank, const monthcheck_statement *held) {
    uint32_t used = monthcheck_lines_used(bank), lines = 0;
    int64_t sum = 0, moved = 0;
    for (uint32_t position = 0; position < used; position++) {
        const monthcheck_line *line = &bank->lines[position];
        if (line->account != held->account || line->void_reason != 0) continue;
        if (line->booked_day < held->from_day || line->booked_day > held->to_day) continue;
        lines++;
        if (!monthcheck_add(sum, line->amount_cents, &sum)) return false;
    }
    if (!monthcheck_subtract(held->closing_cents, held->opening_cents, &moved)) return false;
    return held->void_reason == 0 && lines == held->n_lines && sum == moved;
}

static bool earlier(const monthcheck_bank *bank, uint32_t left, uint32_t right) {
    int32_t left_from;
    int32_t right_from;
    if (right == 0) return true;
    left_from = bank->statements[left - 1u].from_day;
    right_from = bank->statements[right - 1u].from_day;
    return left_from < right_from || (left_from == right_from && left < right);
}

static void keep_first(const monthcheck_bank *bank, uint32_t *kept, uint32_t statement, bool found) {
    if (found && earlier(bank, statement, *kept)) *kept = statement;
}

static void judge(const monthcheck_bank *bank, uint32_t statement, const monthcheck_coverage *result,
                  monthcheck_findings *findings) {
    const monthcheck_statement *held = &bank->statements[statement - 1u];
    bool covers_end = held->from_day <= result->needed_to && result->needed_to <= held->to_day;
    keep_first(bank, &findings->broken, statement, balance_broken(bank, held));
    keep_first(bank, &findings->incomplete, statement, !statement_done(bank, held));
    keep_first(bank, &findings->no_file, statement, held->file == 0);
    if (covers_end && (findings->closing == 0 || earlier(bank, findings->closing, statement))) {
        findings->closing = statement;
    }
}

static void find_problems(const monthcheck_bank *bank, uint32_t account, monthcheck_coverage *result) {
    monthcheck_findings findings = {0, 0, 0, 0};
    uint32_t used = monthcheck_statements_used(bank);
    for (uint32_t position = 0; position < used; position++) {
        const monthcheck_statement *statement = &bank->statements[position];
        if (!counts_for(statement, account)) continue;
        if (statement->to_day < result->needed_from || statement->from_day > result->needed_to) continue;
        judge(bank, position + 1u, result, &findings);
    }
    if (findings.broken != 0) result->balance_break_day = bank->statements[findings.broken - 1u].from_day;
    result->incomplete_statement = (uint16_t)findings.incomplete;
    result->no_file_statement = (uint16_t)findings.no_file;
    if (findings.closing != 0) result->closing_cents = bank->statements[findings.closing - 1u].closing_cents;
}

static bool needed_days(const monthcheck_account *account, int32_t month_first, monthcheck_coverage *result) {
    int32_t to_day = eutime_month_next(month_first) - 1;
    int32_t from_day = account->opened_day > month_first ? account->opened_day : month_first;
    if (account->closed_day != 0 && account->closed_day < to_day) to_day = account->closed_day;
    if (from_day > to_day) return false;
    result->needed_from = from_day;
    result->needed_to = to_day;
    return true;
}

static void judge_month(const monthcheck_account *held, int32_t month_day, monthcheck_coverage *result) {
    result->in_order = result->first_gap_day == 0 && result->balance_break_day == 0 &&
                       result->incomplete_statement == 0 && result->no_file_statement == 0;
    result->closed_not_zero = held->closed_day != 0 && eutime_month_first(held->closed_day) == month_day &&
                              result->closing_cents != 0;
}

bool monthcheck_coverage_of(const monthcheck_bank *bank, uint32_t account, int32_t month_day,
                            monthcheck_coverage *result) {
    const monthcheck_account *held = monthcheck_account_of(bank, account);
    memset(result, 0, sizeof *result);
    if (held == NULL || !monthcheck_month_first(month_day)) return false;
    if (!needed_days(held, month_day, result)) {
        result->in_order = 1;
        return false;
    }
    for (int32_t day = result->needed_from; day <= result->needed_to && result->first_gap_day == 0; day++) {
        if (!day_covered(bank, account, day)) result->first_gap_day = day;
    }
    find_problems(bank, account, result);
    judge_month(held, month_day, result);
    return true;
}

bool monthcheck_line_euro(const monthcheck_bank *bank, uint32_t line, int64_t *euro) {
    const monthcheck_account *account;
    *euro = 0;
    if (bank == NULL || line == 0 || line > monthcheck_lines_used(bank)) return false;
    account = monthcheck_account_of(bank, bank->lines[line - 1u].account);
    if (account == NULL) return false;
    return euro_from_cents(bank->lines[line - 1u].amount_cents, account->currency, euro);
}

recon_line monthcheck_recon_line(const monthcheck_bank *bank, uint32_t line) {
    recon_line result;
    int64_t euro = 0;
    memset(&result, 0, sizeof result);
    if (bank == NULL || line == 0 || line > monthcheck_lines_used(bank)) return result;
    result.line = line;
    result.known = 1;
    result.booked_day = bank->lines[line - 1u].booked_day;
    result.voided = bank->lines[line - 1u].void_reason != 0 ? 1u : 0u;
    result.has_euro = monthcheck_line_euro(bank, line, &euro) ? 1u : 0u;
    result.euro_cents = euro;
    return result;
}
