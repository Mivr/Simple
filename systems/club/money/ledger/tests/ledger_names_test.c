#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

typedef struct {
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
} allowed_t;

static const allowed_t k_allowed[] = {
    {LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_DOOR},
    {LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_BAR},
    {LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_BOTH},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_MATERIALS, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_DELIVERY_HANDLING, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIER_DELIVERY, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_TRANSPORT_WASTE, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_REFUND, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_OWNER_TRANSFER, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_STAFF_ADVANCE, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_PASS_THROUGH, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_OWNER_TRANSFER, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_STAFF_ADVANCE, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_PASS_THROUGH, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_CORRECTION, LEDGER_CATEGORY_COUNT_RECONCILIATION, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_CORRECTION, LEDGER_CATEGORY_COUNT_RECONCILIATION, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_OPENING, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE},
};

static const char *const k_kinds[] = {"income", "expense", "refund", "transfer", "correction", "opening"};

static const char *const k_categories[] = {
    "operations",    "supplies",       "materials",    "delivery_handling", "supplier_delivery",
    "transport_waste", "staff_advance", "owner_transfer", "pass_through",    "count_reconciliation",
};

static bool listed(uint8_t direction, uint8_t kind, uint8_t category, uint8_t till) {
    size_t slot;
    for (slot = 0; slot < sizeof k_allowed / sizeof k_allowed[0]; slot++) {
        const allowed_t *row = &k_allowed[slot];
        if (row->direction == direction && row->kind == kind && row->category == category && row->till == till) {
            return true;
        }
    }
    return false;
}

static void t_every_cell_of_the_combination_table_is_as_listed(ctest_t *t) {
    unsigned direction, kind, category, till, accepted = 0, mismatches = 0;
    for (direction = 0; direction <= 3; direction++) {
        for (kind = 0; kind <= 7; kind++) {
            for (category = 0; category <= 11; category++) {
                for (till = 0; till <= 4; till++) {
                    bool allowed = ledger_combination_ok((uint8_t)direction, (uint8_t)kind, (uint8_t)category,
                                                    (uint8_t)till);
                    if (allowed) accepted++;
                    if (allowed != listed((uint8_t)direction, (uint8_t)kind, (uint8_t)category, (uint8_t)till)) {
                        mismatches++;
                    }
                }
            }
        }
    }
    CHECK_EQ_U64(t, mismatches, 0);
    CHECK_EQ_U64(t, accepted, sizeof k_allowed / sizeof k_allowed[0]);
}

static void t_kind_names_go_to_values_and_back(ctest_t *t) {
    uint8_t kind, value;
    for (kind = 1; kind <= 6; kind++) {
        value = 0;
        CHECK(t, lgfx_str_is(ledger_kind_name(kind), k_kinds[kind - 1]));
        CHECK(t, ledger_kind_from_name(lgfx_str(k_kinds[kind - 1]), &value));
        CHECK_EQ_U64(t, value, kind);
    }
}

static void t_category_names_go_to_values_and_back(ctest_t *t) {
    uint8_t category, value;
    for (category = 1; category <= 10; category++) {
        value = 0;
        CHECK(t, lgfx_str_is(ledger_category_name(category), k_categories[category - 1]));
        CHECK(t, ledger_category_from_name(lgfx_str(k_categories[category - 1]), &value));
        CHECK_EQ_U64(t, value, category);
    }
}

static void t_unknown_names_and_values_are_refused(ctest_t *t) {
    uint8_t value = 42;
    core_str_t empty = {NULL, 0};
    CHECK_EQ_U64(t, ledger_kind_name(0).len, 0);
    CHECK_EQ_U64(t, ledger_kind_name(7).len, 0);
    CHECK_EQ_U64(t, ledger_category_name(0).len, 0);
    CHECK_EQ_U64(t, ledger_category_name(11).len, 0);
    CHECK(t, !ledger_kind_from_name(lgfx_str("Income"), &value));
    CHECK(t, !ledger_kind_from_name(lgfx_str("incom"), &value));
    CHECK(t, !ledger_kind_from_name(lgfx_str("income "), &value));
    CHECK(t, !ledger_kind_from_name(empty, &value));
    CHECK(t, !ledger_kind_from_name(lgfx_str("income"), NULL));
    CHECK(t, !ledger_category_from_name(lgfx_str("count"), &value));
    CHECK(t, !ledger_category_from_name(lgfx_str(""), &value));
    CHECK_EQ_U64(t, value, 42);
}

static void t_default_categories_follow_the_kind(ctest_t *t) {
    CHECK_EQ_U64(t, ledger_default_category(LEDGER_KIND_INCOME), LEDGER_CATEGORY_OPERATIONS);
    CHECK_EQ_U64(t, ledger_default_category(LEDGER_KIND_EXPENSE), LEDGER_CATEGORY_OPERATIONS);
    CHECK_EQ_U64(t, ledger_default_category(LEDGER_KIND_REFUND), LEDGER_CATEGORY_OPERATIONS);
    CHECK_EQ_U64(t, ledger_default_category(LEDGER_KIND_OPENING), LEDGER_CATEGORY_OPERATIONS);
    CHECK_EQ_U64(t, ledger_default_category(LEDGER_KIND_CORRECTION), LEDGER_CATEGORY_COUNT_RECONCILIATION);
    CHECK_EQ_U64(t, ledger_default_category(LEDGER_KIND_TRANSFER), 0);
    CHECK_EQ_U64(t, ledger_default_category(0), 0);
    CHECK_EQ_U64(t, ledger_default_category(7), 0);
}

CTEST_SUITE("ledger_names",
    {"every_cell_of_the_combination_table_is_as_listed", t_every_cell_of_the_combination_table_is_as_listed},
    {"kind_names_go_to_values_and_back", t_kind_names_go_to_values_and_back},
    {"category_names_go_to_values_and_back", t_category_names_go_to_values_and_back},
    {"unknown_names_and_values_are_refused", t_unknown_names_and_values_are_refused},
    {"default_categories_follow_the_kind", t_default_categories_follow_the_kind})
