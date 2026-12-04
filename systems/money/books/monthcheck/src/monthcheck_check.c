#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

typedef bool (*monthcheck_rule)(const monthcheck_scope *scope, monthcheck_item *item);

static const monthcheck_rule computed_items[BOOKS_ITEM_SHIFTS] = {
    monthcheck_item_statements, monthcheck_item_fiscal, monthcheck_item_invoices,
    monthcheck_item_matched,    monthcheck_item_cash,   monthcheck_item_shifts,
};

static const uint8_t target_of_item[MONTHCHECK_ITEMS] = {
    MONTHCHECK_TARGET_STATEMENTS, MONTHCHECK_TARGET_FISCAL, MONTHCHECK_TARGET_INVOICES,
    MONTHCHECK_TARGET_MATCHING,   MONTHCHECK_TARGET_CASH,   MONTHCHECK_TARGET_SHIFTS,
    MONTHCHECK_TARGET_PAPER,      MONTHCHECK_TARGET_UNDOCUMENTED, MONTHCHECK_TARGET_CLOSE,
};

static int64_t last_close_s(const monthcheck_scope *scope) {
    const monthend_month_row *month = monthend_month_of(scope->inputs->months, scope->month);
    return month != NULL ? month->closed_utc : 0;
}

static void person_item(const monthcheck_scope *scope, uint8_t item_kind, monthcheck_item *item) {
    bool done;
    if (item_kind == BOOKS_ITEM_PACKAGE_SENT) {
        done = monthcheck_month_closed(scope) && monthcheck_confirmed(scope, item_kind, last_close_s(scope));
    } else {
        done = monthcheck_confirmed(scope, item_kind, 0);
    }
    if (!done) monthcheck_open(item, MONTHCHECK_CODE_NOT_CONFIRMED, 0);
    monthcheck_settle(scope, item_kind, false, item);
}

static void fill_item(const monthcheck_scope *scope, uint8_t item_kind, int32_t today, monthcheck_item *item) {
    bool known = true;
    int32_t target_day = scope->next_month + target_of_item[item_kind - 1u] - 1;
    item->target_day = target_day;
    if (item_kind <= BOOKS_ITEM_SHIFTS) {
        known = computed_items[item_kind - 1u](scope, item);
    } else if (scope->inputs->months != NULL) {
        person_item(scope, item_kind, item);
    } else {
        known = false;
    }
    if (!known) {
        memset(item, 0, sizeof *item);
        item->state = MONTHCHECK_UNKNOWN;
        item->target_day = target_day;
    } else if (item->state == MONTHCHECK_OPEN && today < item->target_day) {
        item->state = MONTHCHECK_NOT_YET;
    }
}

static bool closable(const monthcheck_list *result) {
    for (uint32_t index = 0; index + 1u < BOOKS_ITEM_PACKAGE_SENT; index++) {
        uint8_t state = result->items[index].state;
        if (state != MONTHCHECK_DONE && state != MONTHCHECK_WAIVED) return false;
    }
    return true;
}

static void before_books(const monthcheck_scope *scope, monthcheck_list *result) {
    for (uint32_t index = 0; index < MONTHCHECK_ITEMS; index++) {
        result->items[index].state = MONTHCHECK_BEFORE_BOOKS;
        result->items[index].target_day = scope->next_month + target_of_item[index] - 1;
    }
}

bool monthcheck_check(const monthcheck_inputs *inputs, int32_t month_day, int32_t today, monthcheck_list *result) {
    monthcheck_scope scope;
    int32_t first_month = monthcheck_first_month(inputs);
    if (result == NULL || !monthcheck_scope_of(inputs, month_day, &scope)) return false;
    memset(result, 0, sizeof *result);
    result->month_day = month_day;
    result->close_from_day = scope.next_month + MONTHCHECK_CLOSE_FROM_DAY - 1;
    result->closed = monthcheck_month_closed(&scope);
    if (first_month != 0 && month_day < first_month) {
        before_books(&scope, result);
        return true;
    }
    for (uint8_t item_kind = BOOKS_ITEM_STATEMENTS; item_kind <= BOOKS_ITEM_PACKAGE_SENT; item_kind++) {
        fill_item(&scope, item_kind, today, &result->items[item_kind - 1u]);
    }
    result->ready = !result->closed && closable(result) && today >= result->close_from_day;
    result->changed = monthcheck_changed(&scope);
    return true;
}
