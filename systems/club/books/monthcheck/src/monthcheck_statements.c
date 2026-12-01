#include <string.h>

#include "systems/club/books/monthcheck/src/monthcheck_internal.h"

static void coverage_gap(const bankbook_coverage_t *coverage, monthcheck_item_t *gap) {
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

static bool account_active(const monthcheck_scope_t *scope, uint8_t account) {
    return bankbook_active(scope->inputs->bankbook, account, scope->month, scope->last_day);
}

bool monthcheck_account_failing(const monthcheck_scope_t *scope, uint8_t account, monthcheck_item_t *gap) {
    bankbook_coverage_t coverage;
    memset(gap, 0, sizeof *gap);
    if (!account_active(scope, account)) return false;
    if (!bankbook_coverage(scope->inputs->bankbook, account, scope->month, &coverage)) return false;
    if (coverage.ok && !coverage.closed_not_zero) return false;
    coverage_gap(&coverage, gap);
    gap->subject = account;
    return true;
}

static void keep_first(monthcheck_item_t *item, const monthcheck_item_t *gap) {
    if (item->state == MONTHCHECK_OPEN) return;
    item->state = MONTHCHECK_OPEN;
    item->code = gap->code;
    item->subject = gap->subject;
    item->day = gap->day;
    item->count = gap->count;
    item->amount_cents = gap->amount_cents;
}

bool monthcheck_any_account(const monthcheck_scope_t *scope) {
    uint8_t account;
    for (account = 1; bankbook_account(scope->inputs->bankbook, account) != NULL; account++) {
        if (account_active(scope, account)) return true;
    }
    return false;
}

bool monthcheck_item_statements(const monthcheck_scope_t *scope, monthcheck_item_t *item) {
    monthcheck_item_t gap;
    bool used_waiver = false;
    uint8_t account;
    if (scope->inputs->bankbook == NULL || scope->inputs->monthend == NULL) return false;
    if (!monthcheck_any_account(scope)) monthcheck_not_set_up(scope, MONTHCHECK_CODE_NO_ACCOUNT, item);
    for (account = 1; bankbook_account(scope->inputs->bankbook, account) != NULL; account++) {
        if (!monthcheck_account_failing(scope, account, &gap)) continue;
        if (monthcheck_waived(scope, MONTHEND_ITEM_STATEMENTS, account, MONTHEND_REPORT_BOTH)) {
            used_waiver = true;
            continue;
        }
        keep_first(item, &gap);
    }
    monthcheck_settle(scope, MONTHEND_ITEM_STATEMENTS, used_waiver, item);
    return true;
}
