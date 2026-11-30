#include "systems/club/money/ledger/src/ledger_internal.h"

static const char *const ledger_kind_names[LEDGER_KIND_SLOTS] = {
    "", "income", "expense", "refund", "transfer", "correction", "opening",
};

static const char *const ledger_category_names[LEDGER_CATEGORY_SLOTS] = {
    "",
    "operations",
    "supplies",
    "materials",
    "delivery_handling",
    "supplier_delivery",
    "transport_waste",
    "staff_advance",
    "owner_transfer",
    "pass_through",
    "count_reconciliation",
};

static const uint16_t ledger_expense_categories =
    (1u << LEDGER_CATEGORY_OPERATIONS) | (1u << LEDGER_CATEGORY_SUPPLIES) | (1u << LEDGER_CATEGORY_MATERIALS) |
    (1u << LEDGER_CATEGORY_DELIVERY_HANDLING) | (1u << LEDGER_CATEGORY_SUPPLIER_DELIVERY) |
    (1u << LEDGER_CATEGORY_TRANSPORT_WASTE);

static const uint16_t ledger_transfer_categories = (1u << LEDGER_CATEGORY_STAFF_ADVANCE) |
                                                   (1u << LEDGER_CATEGORY_OWNER_TRANSFER) |
                                                   (1u << LEDGER_CATEGORY_PASS_THROUGH);

static const uint8_t ledger_in_only = 1u << LEDGER_IN;
static const uint8_t ledger_out_only = 1u << LEDGER_OUT;
static const uint8_t ledger_in_or_out = (1u << LEDGER_IN) | (1u << LEDGER_OUT);

typedef struct {
    uint8_t directions;
    uint16_t categories;
    bool any_till;
} ledger_rule_t;

static const ledger_rule_t ledger_rules[LEDGER_KIND_SLOTS] = {
    {0, 0, false},
    {ledger_in_only, 1u << LEDGER_CATEGORY_OPERATIONS, true},
    {ledger_out_only, ledger_expense_categories, false},
    {ledger_out_only, 1u << LEDGER_CATEGORY_OPERATIONS, false},
    {ledger_in_or_out, ledger_transfer_categories, false},
    {ledger_in_or_out, 1u << LEDGER_CATEGORY_COUNT_RECONCILIATION, false},
    {ledger_in_only, 1u << LEDGER_CATEGORY_OPERATIONS, false},
};

static core_str_t name_at(const char *const *names, size_t n_names, uint8_t value) {
    if (value == 0 || value >= n_names) return (core_str_t){NULL, 0};
    return core_str_from_cstr(names[value]);
}

static bool value_of(const char *const *names, size_t n_names, core_str_t name, uint8_t *value) {
    size_t slot;
    if (value == NULL || name.ptr == NULL || name.len == 0) return false;
    for (slot = 1; slot < n_names; slot++) {
        if (core_str_eq(name, core_str_from_cstr(names[slot]))) {
            *value = (uint8_t)slot;
            return true;
        }
    }
    return false;
}

core_str_t ledger_kind_name(uint8_t kind) {
    return name_at(ledger_kind_names, LEDGER_KIND_SLOTS, kind);
}

bool ledger_kind_from_name(core_str_t name, uint8_t *kind) {
    return value_of(ledger_kind_names, LEDGER_KIND_SLOTS, name, kind);
}

core_str_t ledger_category_name(uint8_t category) {
    return name_at(ledger_category_names, LEDGER_CATEGORY_SLOTS, category);
}

bool ledger_category_from_name(core_str_t name, uint8_t *category) {
    return value_of(ledger_category_names, LEDGER_CATEGORY_SLOTS, name, category);
}

uint8_t ledger_default_category(uint8_t kind) {
    switch (kind) {
    case LEDGER_KIND_INCOME:
    case LEDGER_KIND_EXPENSE:
    case LEDGER_KIND_REFUND:
    case LEDGER_KIND_OPENING: return LEDGER_CATEGORY_OPERATIONS;
    case LEDGER_KIND_CORRECTION: return LEDGER_CATEGORY_COUNT_RECONCILIATION;
    default: return 0;
    }
}

bool ledger_combination_ok(uint8_t direction, uint8_t kind, uint8_t category, uint8_t till) {
    const ledger_rule_t *rule;
    if (kind == 0 || kind >= LEDGER_KIND_SLOTS) return false;
    if (direction == 0 || direction >= LEDGER_DIRECTION_SLOTS) return false;
    if (category == 0 || category >= LEDGER_CATEGORY_SLOTS || till > LEDGER_TILL_BOTH) return false;
    rule = &ledger_rules[kind];
    if ((rule->directions & (1u << direction)) == 0) return false;
    if ((rule->categories & (1u << category)) == 0) return false;
    return till == LEDGER_TILL_NONE || rule->any_till;
}
