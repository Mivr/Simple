#include <string.h>

#include "systems/club/books/monthcheck/src/monthcheck_internal.h"

enum { SOURCE_SPAN = 4, KIND_BITS = 2 };

static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static int64_t largest(const int64_t *values, size_t count, int64_t found) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (magnitude(values[index]) > magnitude(found)) found = values[index];
    }
    return found;
}

static bool kind_waived(uint8_t waived_kinds, uint8_t kind) {
    return (waived_kinds & (1u << kind)) != 0;
}

static uint8_t held_bit(uint8_t kind, uint8_t source) {
    return (uint8_t)(1u << ((kind - FISCAL_REPORT_PAYMENTS) * KIND_BITS + (source - FISCAL_SOURCE_PRINTED)));
}

static bool kind_missing(const fiscal_device_check_t *check, uint8_t kind, monthcheck_item_t *gap) {
    uint8_t source = check->mirror == FISCAL_MIRROR_POS ? FISCAL_SOURCE_PRINTED : FISCAL_SOURCE_ZSUM;
    uint8_t bit = held_bit(kind, source);
    if ((check->held & bit) == 0) {
        gap->code = MONTHCHECK_CODE_REPORT_MISSING;
        gap->count = (uint32_t)kind * SOURCE_SPAN + source;
        return true;
    }
    if (check->mirror == FISCAL_MIRROR_POS && (check->files & bit) == 0) {
        gap->code = MONTHCHECK_CODE_REPORT_NO_FILE;
        gap->count = kind;
        return true;
    }
    return false;
}

static int64_t printed_difference(const fiscal_device_check_t *check, uint8_t waived_kinds) {
    int64_t found = 0;
    if (!kind_waived(waived_kinds, FISCAL_REPORT_PAYMENTS)) {
        found = largest(check->payments_difference, FISCAL_AMOUNTS, found);
    }
    if (!kind_waived(waived_kinds, FISCAL_REPORT_VAT)) found = largest(check->vat_difference, FISCAL_AMOUNTS, found);
    return found;
}

static bool outside_problem(const fiscal_device_check_t *check, uint8_t waived_kinds, monthcheck_item_t *gap) {
    int64_t difference = printed_difference(check, waived_kinds);
    if (check->z_gap) {
        gap->code = MONTHCHECK_CODE_Z_GAP;
        gap->count = check->previous_last_z;
        return true;
    }
    if (check->printed_agrees) return false;
    if (waived_kinds != 0 && magnitude(difference) <= FISCAL_TOLERANCE_CENTS) return false;
    gap->code = MONTHCHECK_CODE_PRINTED_DIFFERS;
    gap->amount_cents = difference;
    return true;
}

static bool device_problem(const fiscal_device_check_t *check, uint8_t waived_kinds, monthcheck_item_t *gap) {
    uint8_t kind;
    for (kind = FISCAL_REPORT_PAYMENTS; kind <= FISCAL_REPORT_VAT; kind++) {
        if (!kind_waived(waived_kinds, kind) && kind_missing(check, kind, gap)) return true;
    }
    if (!kind_waived(waived_kinds, FISCAL_REPORT_VAT) && !check->vat_ok) {
        gap->code = MONTHCHECK_CODE_VAT_NOT_ADDING_UP;
        return true;
    }
    return check->mirror != FISCAL_MIRROR_POS && outside_problem(check, waived_kinds, gap);
}

static uint8_t waived_kinds_of(const monthcheck_scope_t *scope, uint8_t device) {
    uint8_t waived_kinds = 0;
    uint8_t kind;
    for (kind = FISCAL_REPORT_PAYMENTS; kind <= FISCAL_REPORT_VAT; kind++) {
        if (monthcheck_waived(scope, MONTHEND_ITEM_FISCAL, device, kind)) waived_kinds |= (uint8_t)(1u << kind);
    }
    return waived_kinds;
}

bool monthcheck_device_failing(const monthcheck_scope_t *scope, uint8_t device, bool *waiver_used,
                               monthcheck_item_t *gap) {
    fiscal_device_check_t check;
    uint8_t waived_kinds;
    memset(gap, 0, sizeof *gap);
    if (!fiscal_active(scope->inputs->fiscal, device, scope->month)) return false;
    if (!fiscal_device_check(scope->inputs->fiscal, device, scope->month, &check) || check.ok) return false;
    if (monthcheck_waived(scope, MONTHEND_ITEM_FISCAL, device, MONTHEND_REPORT_BOTH)) {
        *waiver_used = true;
        return false;
    }
    waived_kinds = waived_kinds_of(scope, device);
    gap->subject = device;
    if (device_problem(&check, waived_kinds, gap)) return true;
    *waiver_used = true;
    return false;
}

bool monthcheck_any_device(const monthcheck_scope_t *scope) {
    uint8_t device;
    for (device = 1; fiscal_device(scope->inputs->fiscal, device) != NULL; device++) {
        if (fiscal_active(scope->inputs->fiscal, device, scope->month)) return true;
    }
    return false;
}

static bool register_has_waiver(const monthcheck_scope_t *scope, uint8_t register_kind) {
    const fiscal_device_t *record;
    uint8_t device;
    for (device = 1; (record = fiscal_device(scope->inputs->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || !fiscal_active(scope->inputs->fiscal, device, scope->month)) {
            continue;
        }
        if (monthcheck_waived(scope, MONTHEND_ITEM_FISCAL, device, MONTHEND_REPORT_BOTH)) return true;
        if (waived_kinds_of(scope, device) != 0) return true;
    }
    return false;
}

static bool register_differs(const monthcheck_scope_t *scope, uint8_t register_kind, monthcheck_item_t *gap) {
    fiscal_compare_t compare;
    if (!fiscal_compare(scope->inputs->fiscal, scope->inputs->sales, register_kind, scope->month, &compare)) {
        return false;
    }
    if (compare.ok) return false;
    gap->code = MONTHCHECK_CODE_RECEIPTS_DIFFER;
    gap->subject = register_kind;
    gap->amount_cents = largest(compare.vat_difference, FISCAL_RATES,
                                largest(compare.payments_difference, FISCAL_AMOUNTS, 0));
    return true;
}

static void take_gap(monthcheck_item_t *item, const monthcheck_item_t *gap) {
    if (item->state == MONTHCHECK_OPEN) return;
    item->state = MONTHCHECK_OPEN;
    item->code = gap->code;
    item->subject = gap->subject;
    item->count = gap->count;
    item->amount_cents = gap->amount_cents;
}

static void check_registers(const monthcheck_scope_t *scope, monthcheck_item_t *item) {
    monthcheck_item_t gap;
    uint8_t register_kind;
    if (scope->month < MONTHCHECK_EURO_FROM_DAY) return;
    for (register_kind = SALES_REG_DOOR; register_kind <= SALES_REG_OTHER; register_kind++) {
        memset(&gap, 0, sizeof gap);
        if (register_has_waiver(scope, register_kind)) continue;
        if (register_differs(scope, register_kind, &gap)) take_gap(item, &gap);
    }
}

bool monthcheck_item_fiscal(const monthcheck_scope_t *scope, monthcheck_item_t *item) {
    monthcheck_item_t gap;
    bool used_waiver = false;
    uint8_t device;
    if (scope->inputs->fiscal == NULL || scope->inputs->sales == NULL || scope->inputs->monthend == NULL) return false;
    if (!monthcheck_any_device(scope)) {
        monthcheck_not_set_up(scope, MONTHCHECK_CODE_NO_DEVICE, item);
        monthcheck_settle(scope, MONTHEND_ITEM_FISCAL, false, item);
        return true;
    }
    for (device = 1; fiscal_device(scope->inputs->fiscal, device) != NULL; device++) {
        if (monthcheck_device_failing(scope, device, &used_waiver, &gap)) take_gap(item, &gap);
    }
    check_registers(scope, item);
    monthcheck_settle(scope, MONTHEND_ITEM_FISCAL, used_waiver, item);
    return true;
}
