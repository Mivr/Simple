#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum { SOURCE_SPAN = 4, KIND_BITS = 2 };

static int64_t largest(const int64_t *values, size_t count, int64_t found) {
    for (size_t index = 0; index < count; index++) {
        if (monthcheck_magnitude(values[index]) > monthcheck_magnitude(found)) found = values[index];
    }
    return found;
}

static bool kind_waived(uint8_t waived_kinds, uint8_t kind) {
    return (waived_kinds & (1u << kind)) != 0;
}

static bool kind_missing(const fiscal_device_check *check, uint8_t kind, monthcheck_item *gap) {
    uint8_t source = check->mirror == BOOKS_MIRROR_POS ? BOOKS_REPORT_PRINTED : BOOKS_REPORT_ZSUM;
    uint8_t bit = (uint8_t)(1u << ((kind - BOOKS_REPORT_PAYMENTS) * KIND_BITS + (source - BOOKS_REPORT_PRINTED)));
    if ((check->held & bit) == 0) {
        gap->code = MONTHCHECK_CODE_REPORT_MISSING;
        gap->count = (uint32_t)kind * SOURCE_SPAN + source;
        return true;
    }
    if (check->mirror == BOOKS_MIRROR_POS && (check->files & bit) == 0) {
        gap->code = MONTHCHECK_CODE_REPORT_NO_FILE;
        gap->count = kind;
        return true;
    }
    return false;
}

static bool outside_problem(const fiscal_device_check *check, uint8_t waived_kinds, monthcheck_item *gap) {
    int64_t difference = 0;
    if (!kind_waived(waived_kinds, BOOKS_REPORT_PAYMENTS)) {
        difference = largest(check->payments_difference, BOOKS_AMOUNTS, difference);
    }
    if (!kind_waived(waived_kinds, BOOKS_REPORT_VAT)) {
        difference = largest(check->vat_difference, BOOKS_AMOUNTS, difference);
    }
    if (check->z_gap) {
        gap->code = MONTHCHECK_CODE_Z_GAP;
        gap->count = check->previous_last_z;
        return true;
    }
    if (check->printed_agrees) return false;
    if (waived_kinds != 0 && monthcheck_magnitude(difference) <= FISCAL_TOLERANCE_CENTS) return false;
    gap->code = MONTHCHECK_CODE_PRINTED_DIFFERS;
    gap->amount_cents = difference;
    return true;
}

static bool device_problem(const fiscal_device_check *check, uint8_t waived_kinds, monthcheck_item *gap) {
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        if (!kind_waived(waived_kinds, kind) && kind_missing(check, kind, gap)) return true;
    }
    if (!kind_waived(waived_kinds, BOOKS_REPORT_VAT) && !check->vat_ok) {
        gap->code = MONTHCHECK_CODE_VAT_NOT_ADDING_UP;
        return true;
    }
    return check->mirror != BOOKS_MIRROR_POS && outside_problem(check, waived_kinds, gap);
}

static uint8_t waived_kinds_of(const monthcheck_scope *scope, uint8_t device) {
    uint8_t waived_kinds = 0;
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        if (monthcheck_waived(scope, BOOKS_ITEM_FISCAL, device, kind)) waived_kinds |= (uint8_t)(1u << kind);
    }
    return waived_kinds;
}

bool monthcheck_device_failing(const monthcheck_scope *scope, uint8_t device, bool *waiver_used,
                               monthcheck_item *gap) {
    fiscal_device_check check;
    uint8_t waived_kinds;
    memset(gap, 0, sizeof *gap);
    if (!fiscal_active(scope->inputs->fiscal, device, scope->month)) return false;
    if (!fiscal_device_check_of(scope->inputs->fiscal, device, scope->month, &check) || check.in_order) return false;
    if (monthcheck_waived(scope, BOOKS_ITEM_FISCAL, device, BOOKS_REPORT_BOTH)) {
        *waiver_used = true;
        return false;
    }
    waived_kinds = waived_kinds_of(scope, device);
    gap->subject = device;
    if (device_problem(&check, waived_kinds, gap)) return true;
    *waiver_used = true;
    return false;
}

static bool register_has_waiver(const monthcheck_scope *scope, uint8_t register_kind) {
    const books_fiscal_device_set *record;
    for (uint8_t device = 1; (record = fiscal_device(scope->inputs->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || !fiscal_active(scope->inputs->fiscal, device, scope->month)) {
            continue;
        }
        if (monthcheck_waived(scope, BOOKS_ITEM_FISCAL, device, BOOKS_REPORT_BOTH)) return true;
        if (waived_kinds_of(scope, device) != 0) return true;
    }
    return false;
}

static bool register_differs(const monthcheck_scope *scope, uint8_t register_kind, monthcheck_item *gap) {
    fiscal_compare compare;
    fiscal_month month = {.month_day = scope->month, .register_kind = register_kind};
    if (!fiscal_compare_of(scope->inputs->fiscal, scope->inputs->sales, &month, &compare) || compare.in_order) {
        return false;
    }
    gap->code = MONTHCHECK_CODE_RECEIPTS_DIFFER;
    gap->subject = register_kind;
    gap->amount_cents = largest(compare.vat_difference, BOOKS_RATES,
                                largest(compare.payments_difference, BOOKS_AMOUNTS, 0));
    return true;
}

static void check_registers(const monthcheck_scope *scope, monthcheck_item *item) {
    monthcheck_item gap;
    if (scope->month < MONTHCHECK_EURO_FROM_DAY) return;
    for (uint8_t register_kind = BOOKS_REGISTER_DOOR; register_kind <= BOOKS_REGISTER_OTHER; register_kind++) {
        memset(&gap, 0, sizeof gap);
        if (register_has_waiver(scope, register_kind)) continue;
        if (register_differs(scope, register_kind, &gap)) monthcheck_take_gap(item, &gap);
    }
}

static bool any_device(const monthcheck_scope *scope) {
    for (uint8_t device = 1; fiscal_device(scope->inputs->fiscal, device) != NULL; device++) {
        if (fiscal_active(scope->inputs->fiscal, device, scope->month)) return true;
    }
    return false;
}

bool monthcheck_item_fiscal(const monthcheck_scope *scope, monthcheck_item *item) {
    monthcheck_item gap;
    bool used_waiver = false;
    if (scope->inputs->fiscal == NULL || scope->inputs->sales == NULL || scope->inputs->months == NULL) return false;
    if (!any_device(scope)) {
        monthcheck_not_set_up(scope, MONTHCHECK_CODE_NO_DEVICE, item);
        monthcheck_settle(scope, BOOKS_ITEM_FISCAL, false, item);
        return true;
    }
    for (uint8_t device = 1; fiscal_device(scope->inputs->fiscal, device) != NULL; device++) {
        if (monthcheck_device_failing(scope, device, &used_waiver, &gap)) monthcheck_take_gap(item, &gap);
    }
    check_registers(scope, item);
    monthcheck_settle(scope, BOOKS_ITEM_FISCAL, used_waiver, item);
    return true;
}
