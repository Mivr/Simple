#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

static void coverage_gap(const monthcheck_coverage *coverage, monthcheck_item *gap) {
    if (coverage->first_gap_day != 0) {
        gap->code = MONTHCHECK_CODE_STATEMENT_GAP;
        gap->day = coverage->first_gap_day;
    } else if (coverage->balance_break_day != 0) {
        gap->code = MONTHCHECK_CODE_BALANCE_BREAK;
        gap->day = coverage->balance_break_day;
    } else if (coverage->incomplete_statement != 0) {
        gap->code = MONTHCHECK_CODE_STATEMENT_INCOMPLETE;
        gap->count = coverage->incomplete_statement;
    } else if (coverage->no_file_statement != 0) {
        gap->code = MONTHCHECK_CODE_STATEMENT_NO_FILE;
        gap->count = coverage->no_file_statement;
    } else {
        gap->code = MONTHCHECK_CODE_CLOSED_NOT_ZERO;
        gap->amount_cents = coverage->closing_cents;
    }
}

bool monthcheck_account_failing(const monthcheck_scope *scope, uint32_t account, monthcheck_item *gap) {
    monthcheck_coverage coverage;
    memset(gap, 0, sizeof *gap);
    if (!monthcheck_active(scope->inputs->bank, account, scope->month, scope->last_day)) return false;
    if (!monthcheck_coverage_of(scope->inputs->bank, account, scope->month, &coverage)) return false;
    if (coverage.in_order && !coverage.closed_not_zero) return false;
    coverage_gap(&coverage, gap);
    gap->subject = account;
    return true;
}

bool monthcheck_item_statements(const monthcheck_scope *scope, monthcheck_item *item) {
    monthcheck_item gap;
    bool used_waiver = false;
    uint32_t used;
    if (scope->inputs->bank == NULL || scope->inputs->months == NULL) return false;
    if (!monthcheck_any_account(scope)) monthcheck_not_set_up(scope, MONTHCHECK_CODE_NO_ACCOUNT, item);
    used = monthcheck_accounts_used(scope->inputs->bank);
    for (uint32_t account = 1; account <= used; account++) {
        if (!monthcheck_account_failing(scope, account, &gap)) continue;
        if (monthcheck_waived(scope, BOOKS_ITEM_STATEMENTS, (uint8_t)account, BOOKS_REPORT_BOTH)) {
            used_waiver = true;
            continue;
        }
        monthcheck_take_gap(item, &gap);
    }
    monthcheck_settle(scope, BOOKS_ITEM_STATEMENTS, used_waiver, item);
    return true;
}
