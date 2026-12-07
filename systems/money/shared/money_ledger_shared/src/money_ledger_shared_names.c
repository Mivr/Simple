#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

const int32_t money_ledger_shared_denomination_cents[LEDGER_SHARED_DENOMINATIONS] = {
    50000, 20000, 10000, 5000, 2000, 1000, 500, 200, 100,
};

enum {
    ONLY_IN = 1 << LEDGER_SHARED_IN,
    ONLY_OUT = 1 << LEDGER_SHARED_OUT,
    IN_OR_OUT = ONLY_IN | ONLY_OUT,
    OPERATIONS = 1 << LEDGER_SHARED_CATEGORY_OPERATIONS,
    EXPENSES = (1 << LEDGER_SHARED_CATEGORY_OPERATIONS) | (1 << LEDGER_SHARED_CATEGORY_SUPPLIES) |
               (1 << LEDGER_SHARED_CATEGORY_MATERIALS) | (1 << LEDGER_SHARED_CATEGORY_DELIVERY_HANDLING) |
               (1 << LEDGER_SHARED_CATEGORY_SUPPLIER_DELIVERY) | (1 << LEDGER_SHARED_CATEGORY_TRANSPORT_WASTE),
    TRANSFERS = (1 << LEDGER_SHARED_CATEGORY_STAFF_ADVANCE) | (1 << LEDGER_SHARED_CATEGORY_OWNER_TRANSFER) |
                (1 << LEDGER_SHARED_CATEGORY_PASS_THROUGH),
    RECONCILIATION = 1 << LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION
};

typedef struct rule {
    uint8_t directions;
    uint16_t categories;
    bool any_till;
} rule;

static const char *const kind_names[LEDGER_SHARED_KIND_SLOTS] = {
    "", "income", "expense", "refund", "transfer", "correction", "opening",
};

static const char *const category_names[LEDGER_SHARED_CATEGORY_SLOTS] = {
    "", "operations", "supplies", "materials", "delivery_handling", "supplier_delivery",
    "transport_waste", "staff_advance", "owner_transfer", "pass_through", "count_reconciliation",
};

static const rule rules[LEDGER_SHARED_KIND_SLOTS] = {
    {0, 0, false},
    {ONLY_IN, OPERATIONS, true},
    {ONLY_OUT, EXPENSES, false},
    {ONLY_OUT, OPERATIONS, false},
    {IN_OR_OUT, TRANSFERS, false},
    {IN_OR_OUT, RECONCILIATION, false},
    {ONLY_IN, OPERATIONS, false},
};

static core_str_t name_at(const char *const *names, size_t count, uint8_t value) {
    if (value == 0 || value >= count) return (core_str_t){NULL, 0};
    return core_str_from_cstr(names[value]);
}

static bool value_of(const char *const *names, size_t count, core_str_t name, uint8_t *value) {
    if (value == NULL || name.ptr == NULL || name.len == 0) return false;
    for (size_t slot = 1; slot < count; slot++) {
        if (core_str_eq(name, core_str_from_cstr(names[slot]))) {
            *value = (uint8_t)slot;
            return true;
        }
    }
    return false;
}

core_str_t money_ledger_shared_kind_name(uint8_t kind) {
    return name_at(kind_names, LEDGER_SHARED_KIND_SLOTS, kind);
}

bool money_ledger_shared_kind_from_name(core_str_t name, uint8_t *kind) {
    return value_of(kind_names, LEDGER_SHARED_KIND_SLOTS, name, kind);
}

core_str_t money_ledger_shared_category_name(uint8_t category) {
    return name_at(category_names, LEDGER_SHARED_CATEGORY_SLOTS, category);
}

bool money_ledger_shared_category_from_name(core_str_t name, uint8_t *category) {
    return value_of(category_names, LEDGER_SHARED_CATEGORY_SLOTS, name, category);
}

uint8_t money_ledger_shared_default_category(uint8_t kind) {
    switch (kind) {
    case LEDGER_SHARED_KIND_INCOME:
    case LEDGER_SHARED_KIND_EXPENSE:
    case LEDGER_SHARED_KIND_REFUND:
    case LEDGER_SHARED_KIND_OPENING: return LEDGER_SHARED_CATEGORY_OPERATIONS;
    case LEDGER_SHARED_KIND_CORRECTION: return LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION;
    default: return 0;
    }
}

static bool kind_and_direction_ok(uint8_t direction, uint8_t kind) {
    if (kind == 0 || kind >= LEDGER_SHARED_KIND_SLOTS) return false;
    return direction != 0 && direction < LEDGER_SHARED_DIRECTION_SLOTS;
}

bool money_ledger_shared_combination_ok(uint8_t direction, uint8_t kind, uint8_t category, uint8_t till) {
    const rule *held;
    if (!kind_and_direction_ok(direction, kind)) return false;
    if (category == 0 || category >= LEDGER_SHARED_CATEGORY_SLOTS || till > LEDGER_SHARED_TILL_BOTH) return false;
    held = &rules[kind];
    if ((held->directions & (1u << direction)) == 0) return false;
    if ((held->categories & (1u << category)) == 0) return false;
    return till == LEDGER_SHARED_TILL_NONE || held->any_till;
}
