#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthcheck/src/monthcheck_internal.h"

bool monthcheck_scope_of(const monthcheck_inputs_t *inputs, int32_t month_day, monthcheck_scope_t *out) {
    if (inputs == NULL || out == NULL) return false;
    if (month_day < MONTHEND_DAY_MIN || month_day > MONTHEND_DAY_MAX) return false;
    if (eutime_month_first(month_day) != month_day) return false;
    out->inputs = inputs;
    out->month = month_day;
    out->next_month = eutime_month_next(month_day);
    out->last_day = out->next_month - 1;
    return out->next_month > month_day;
}

static const monthend_mark_t *live_mark(const monthcheck_scope_t *scope, uint8_t item, uint8_t subject,
                                        uint8_t report) {
    if (scope->inputs->monthend == NULL) return NULL;
    return monthend_mark(scope->inputs->monthend, scope->month, item, subject, report);
}

bool monthcheck_waived(const monthcheck_scope_t *scope, uint8_t item, uint8_t subject, uint8_t report) {
    const monthend_mark_t *mark = live_mark(scope, item, subject, report);
    return mark != NULL && mark->action == MONTHEND_WAIVE;
}

bool monthcheck_confirmed(const monthcheck_scope_t *scope, uint8_t item, int64_t after_utc) {
    const monthend_mark_t *mark = live_mark(scope, item, 0, 0);
    return mark != NULL && mark->action == MONTHEND_CONFIRM && mark->decided_utc > after_utc;
}

void monthcheck_open(monthcheck_item_t *item, uint8_t code, uint32_t subject) {
    if (item->state == MONTHCHECK_OPEN) return;
    item->state = MONTHCHECK_OPEN;
    item->code = code;
    item->subject = subject;
}

void monthcheck_not_set_up(const monthcheck_scope_t *scope, uint8_t code, monthcheck_item_t *item) {
    monthcheck_open(item, code, 0);
    item->day = scope->month;
}

static void clear_gap(monthcheck_item_t *item) {
    int32_t target_day = item->target_day;
    memset(item, 0, sizeof *item);
    item->target_day = target_day;
}

void monthcheck_settle(const monthcheck_scope_t *scope, uint8_t item_kind, bool used_waiver, monthcheck_item_t *item) {
    bool waivable = item_kind <= MONTHEND_ITEM_SHIFTS;
    if (item->state == MONTHCHECK_OPEN) {
        if (!waivable || !monthcheck_waived(scope, item_kind, 0, 0)) return;
        used_waiver = true;
    }
    clear_gap(item);
    item->state = used_waiver ? MONTHCHECK_WAIVED : MONTHCHECK_DONE;
}

bool monthcheck_month_closed(const monthcheck_scope_t *scope) {
    const monthend_month_t *row;
    if (scope->inputs->monthend == NULL) return false;
    row = monthend_month(scope->inputs->monthend, scope->month);
    return row != NULL && row->state == MONTHEND_STATE_CLOSED;
}

int32_t monthcheck_first_month(const monthcheck_inputs_t *inputs) {
    const bankbook_account_t *account;
    int32_t earliest = 0;
    uint8_t number;
    if (inputs == NULL || inputs->bankbook == NULL) return 0;
    for (number = 1; (account = bankbook_account(inputs->bankbook, number)) != NULL; number++) {
        if (account->opened_day > 0 && (earliest == 0 || account->opened_day < earliest)) {
            earliest = account->opened_day;
        }
    }
    return earliest == 0 ? 0 : eutime_month_first(earliest);
}
