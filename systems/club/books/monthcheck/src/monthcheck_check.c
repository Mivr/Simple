#include <string.h>

#include "systems/club/books/monthcheck/src/monthcheck_internal.h"

typedef bool (*monthcheck_rule_t)(const monthcheck_scope_t *scope, monthcheck_item_t *item);

static const monthcheck_rule_t computed_items[MONTHEND_ITEM_SHIFTS] = {
    monthcheck_item_statements, monthcheck_item_fiscal, monthcheck_item_invoices,
    monthcheck_item_matched,    monthcheck_item_cash,   monthcheck_item_shifts,
};

static const uint8_t target_of_item[MONTHEND_ITEMS] = {
    MONTHCHECK_TARGET_STATEMENTS, MONTHCHECK_TARGET_FISCAL, MONTHCHECK_TARGET_INVOICES,
    MONTHCHECK_TARGET_MATCHING,   MONTHCHECK_TARGET_CASH,   MONTHCHECK_TARGET_SHIFTS,
    MONTHCHECK_TARGET_PAPER,      MONTHCHECK_TARGET_UNDOCUMENTED, MONTHCHECK_TARGET_CLOSE,
};

static int64_t last_close_utc(const monthcheck_scope_t *scope) {
    const monthend_month_t *row = monthend_month(scope->inputs->monthend, scope->month);
    return row != NULL ? row->closed_utc : 0;
}

static void person_item(const monthcheck_scope_t *scope, uint8_t item_kind, monthcheck_item_t *item) {
    bool done;
    if (item_kind == MONTHEND_ITEM_PACKAGE_SENT) {
        done = monthcheck_month_closed(scope) && monthcheck_confirmed(scope, item_kind, last_close_utc(scope));
    } else {
        done = monthcheck_confirmed(scope, item_kind, 0);
    }
    if (!done) monthcheck_open(item, MONTHCHECK_CODE_NOT_CONFIRMED, 0);
    monthcheck_settle(scope, item_kind, false, item);
}

static void fill_item(const monthcheck_scope_t *scope, uint8_t item_kind, int32_t today, monthcheck_item_t *item) {
    bool known = true;
    item->target_day = scope->next_month + target_of_item[item_kind - 1u] - 1;
    if (item_kind <= MONTHEND_ITEM_SHIFTS) {
        known = computed_items[item_kind - 1u](scope, item);
    } else if (scope->inputs->monthend != NULL) {
        person_item(scope, item_kind, item);
    } else {
        known = false;
    }
    if (!known) {
        memset(item, 0, sizeof *item);
        item->state = MONTHCHECK_UNKNOWN;
        item->target_day = scope->next_month + target_of_item[item_kind - 1u] - 1;
    } else if (item->state == MONTHCHECK_OPEN && today < item->target_day) {
        item->state = MONTHCHECK_NOT_YET;
    }
}

static bool settled(const monthcheck_item_t *item) {
    return item->state == MONTHCHECK_DONE || item->state == MONTHCHECK_WAIVED;
}

static bool closable(const monthcheck_t *out) {
    uint8_t index;
    for (index = 0; index < MONTHEND_ITEM_PACKAGE_SENT - 1u; index++) {
        if (!settled(&out->items[index])) return false;
    }
    return true;
}

static void before_books(const monthcheck_scope_t *scope, monthcheck_t *out) {
    uint8_t index;
    for (index = 0; index < MONTHEND_ITEMS; index++) {
        out->items[index].state = MONTHCHECK_BEFORE_BOOKS;
        out->items[index].target_day = scope->next_month + target_of_item[index] - 1;
    }
}

bool monthcheck_check(const monthcheck_inputs_t *inputs, int32_t month_day, int32_t today, monthcheck_t *out) {
    monthcheck_scope_t scope;
    int32_t first_month;
    uint8_t item_kind;
    if (out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (!monthcheck_scope_of(inputs, month_day, &scope)) return false;
    out->month_day = month_day;
    out->close_from_day = scope.next_month + MONTHEND_CLOSE_FROM_DAY - 1;
    out->closed = monthcheck_month_closed(&scope);
    first_month = monthcheck_first_month(inputs);
    if (first_month != 0 && month_day < first_month) {
        before_books(&scope, out);
        return true;
    }
    for (item_kind = MONTHEND_ITEM_STATEMENTS; item_kind <= MONTHEND_ITEM_PACKAGE_SENT; item_kind++) {
        fill_item(&scope, item_kind, today, &out->items[item_kind - 1u]);
    }
    out->ready = !out->closed && closable(out) && today >= out->close_from_day;
    out->changed = monthcheck_changed(&scope);
    return true;
}
