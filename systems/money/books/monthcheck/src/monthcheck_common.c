#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

bool monthcheck_scope_of(const monthcheck_inputs *inputs, int32_t month_day, monthcheck_scope *result) {
    if (inputs == NULL || result == NULL || !monthcheck_month_first(month_day)) return false;
    result->inputs = inputs;
    result->month = month_day;
    result->next_month = eutime_month_next(month_day);
    result->last_day = result->next_month - 1;
    return result->next_month > month_day;
}

static const monthcheck_mark *live_mark(const monthcheck_scope *scope, uint8_t item, uint8_t subject,
                                        uint8_t report) {
    monthcheck_mark key = {.month_day = scope->month, .item = item, .subject = subject, .report = report};
    return monthcheck_mark_of(scope->inputs->months, &key);
}

bool monthcheck_waived(const monthcheck_scope *scope, uint8_t item, uint8_t subject, uint8_t report) {
    const monthcheck_mark *mark = live_mark(scope, item, subject, report);
    return mark != NULL && mark->action == BOOKS_MARK_WAIVE;
}

bool monthcheck_confirmed(const monthcheck_scope *scope, uint8_t item, int64_t after_s) {
    const monthcheck_mark *mark = live_mark(scope, item, 0, 0);
    return mark != NULL && mark->action == BOOKS_MARK_CONFIRM && mark->decided_s > after_s;
}

void monthcheck_open(monthcheck_item *item, uint8_t code, uint32_t subject) {
    if (item->state == MONTHCHECK_OPEN) return;
    item->state = MONTHCHECK_OPEN;
    item->code = code;
    item->subject = subject;
}

void monthcheck_take_gap(monthcheck_item *item, const monthcheck_item *gap) {
    if (item->state == MONTHCHECK_OPEN) return;
    item->state = MONTHCHECK_OPEN;
    item->code = gap->code;
    item->subject = gap->subject;
    item->day = gap->day;
    item->count = gap->count;
    item->amount_cents = gap->amount_cents;
}

void monthcheck_not_set_up(const monthcheck_scope *scope, uint8_t code, monthcheck_item *item) {
    monthcheck_open(item, code, 0);
    item->day = scope->month;
}

void monthcheck_settle(const monthcheck_scope *scope, uint8_t item_kind, bool used_waiver, monthcheck_item *item) {
    int32_t target_day = item->target_day;
    if (item->state == MONTHCHECK_OPEN) {
        if (item_kind > BOOKS_ITEM_SHIFTS || !monthcheck_waived(scope, item_kind, 0, 0)) return;
        used_waiver = true;
    }
    memset(item, 0, sizeof *item);
    item->target_day = target_day;
    item->state = used_waiver ? MONTHCHECK_WAIVED : MONTHCHECK_DONE;
}

bool monthcheck_month_closed(const monthcheck_scope *scope) {
    const monthcheck_month *month = monthcheck_month_of(scope->inputs->months, scope->month);
    return month != NULL && month->state == MONTHCHECK_MONTH_CLOSED;
}

int32_t monthcheck_first_month(const monthcheck_inputs *inputs) {
    int32_t earliest = 0;
    uint32_t used;
    if (inputs == NULL || inputs->bank == NULL) return 0;
    used = monthcheck_accounts_used(inputs->bank);
    for (uint32_t position = 0; position < used; position++) {
        int32_t opened = inputs->bank->accounts[position].opened_day;
        if (opened > 0 && (earliest == 0 || opened < earliest)) earliest = opened;
    }
    return earliest == 0 ? 0 : eutime_month_first(earliest);
}

bool monthcheck_any_account(const monthcheck_scope *scope) {
    uint32_t used = monthcheck_accounts_used(scope->inputs->bank);
    for (uint32_t account = 1; account <= used; account++) {
        if (monthcheck_active(scope->inputs->bank, account, scope->month, scope->last_day)) return true;
    }
    return false;
}
