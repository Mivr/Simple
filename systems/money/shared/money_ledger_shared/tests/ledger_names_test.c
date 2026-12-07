#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

typedef struct allowed_row {
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
} allowed_row;

static const allowed_row allowed_rows[] = {
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_DOOR},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_BAR},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_BOTH},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_MATERIALS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_DELIVERY_HANDLING, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIER_DELIVERY, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_TRANSPORT_WASTE, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_REFUND, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_OWNER_TRANSFER, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_PASS_THROUGH, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_OWNER_TRANSFER, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_PASS_THROUGH, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
};

static const char *const kind_words[] = {"income", "expense", "refund", "transfer", "correction", "opening"};

static const char *const category_words[] = {
    "operations",    "supplies",       "materials",    "delivery_handling", "supplier_delivery",
    "transport_waste", "staff_advance", "owner_transfer", "pass_through",    "count_reconciliation",
};

static bool listed(uint8_t direction, uint8_t kind, uint8_t category, uint8_t till) {
    size_t slot;
    for (slot = 0; slot < sizeof allowed_rows / sizeof allowed_rows[0]; slot++) {
        const allowed_row *row = &allowed_rows[slot];
        if (row->direction == direction && row->kind == kind && row->category == category && row->till == till) {
            return true;
        }
    }
    return false;
}

static void t_every_cell_of_the_combination_table_is_as_listed(ctest_t *test) {
    unsigned accepted = 0;
    unsigned mismatches = 0;
    for (unsigned cell = 0; cell < 4u * 8u * 12u * 5u; cell++) {
        uint8_t till = (uint8_t)(cell % 5u);
        uint8_t category = (uint8_t)(cell / 5u % 12u);
        uint8_t kind = (uint8_t)(cell / 60u % 8u);
        uint8_t direction = (uint8_t)(cell / 480u);
        bool allowed = money_ledger_shared_combination_ok(direction, kind, category, till);
        if (allowed) accepted++;
        if (allowed != listed(direction, kind, category, till)) mismatches++;
    }
    CHECK_EQ_U64(test, mismatches, 0);
    CHECK_EQ_U64(test, accepted, sizeof allowed_rows / sizeof allowed_rows[0]);
}

static void t_kind_names_go_to_values_and_back(ctest_t *test) {
    uint8_t kind, value;
    for (kind = 1; kind <= 6; kind++) {
        value = 0;
        CHECK(test, ledger_scene_text_is(money_ledger_shared_kind_name(kind), kind_words[kind - 1]));
        CHECK(test, money_ledger_shared_kind_from_name(ledger_scene_str(kind_words[kind - 1]), &value));
        CHECK_EQ_U64(test, value, kind);
    }
}

static void t_category_names_go_to_values_and_back(ctest_t *test) {
    uint8_t category, value;
    for (category = 1; category <= 10; category++) {
        value = 0;
        CHECK(test, ledger_scene_text_is(money_ledger_shared_category_name(category), category_words[category - 1]));
        CHECK(test, money_ledger_shared_category_from_name(ledger_scene_str(category_words[category - 1]), &value));
        CHECK_EQ_U64(test, value, category);
    }
}

static void t_unknown_names_and_values_are_refused(ctest_t *test) {
    uint8_t value = 42;
    core_str_t empty = {NULL, 0};
    CHECK_EQ_U64(test, money_ledger_shared_kind_name(0).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_kind_name(7).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_category_name(0).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_category_name(11).len, 0);
    CHECK(test, !money_ledger_shared_kind_from_name(ledger_scene_str("Income"), &value));
    CHECK(test, !money_ledger_shared_kind_from_name(ledger_scene_str("incom"), &value));
    CHECK(test, !money_ledger_shared_kind_from_name(ledger_scene_str("income "), &value));
    CHECK(test, !money_ledger_shared_kind_from_name(empty, &value));
    CHECK(test, !money_ledger_shared_kind_from_name(ledger_scene_str("income"), NULL));
    CHECK(test, !money_ledger_shared_category_from_name(ledger_scene_str("count"), &value));
    CHECK(test, !money_ledger_shared_category_from_name(ledger_scene_str(""), &value));
    CHECK_EQ_U64(test, value, 42);
}

static void t_default_categories_follow_the_kind(ctest_t *test) {
    CHECK_EQ_U64(test, money_ledger_shared_default_category(LEDGER_SHARED_KIND_INCOME), LEDGER_SHARED_CATEGORY_OPERATIONS);
    CHECK_EQ_U64(test, money_ledger_shared_default_category(LEDGER_SHARED_KIND_EXPENSE), LEDGER_SHARED_CATEGORY_OPERATIONS);
    CHECK_EQ_U64(test, money_ledger_shared_default_category(LEDGER_SHARED_KIND_REFUND), LEDGER_SHARED_CATEGORY_OPERATIONS);
    CHECK_EQ_U64(test, money_ledger_shared_default_category(LEDGER_SHARED_KIND_OPENING), LEDGER_SHARED_CATEGORY_OPERATIONS);
    CHECK_EQ_U64(test, money_ledger_shared_default_category(LEDGER_SHARED_KIND_CORRECTION), LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION);
    CHECK_EQ_U64(test, money_ledger_shared_default_category(LEDGER_SHARED_KIND_TRANSFER), 0);
    CHECK_EQ_U64(test, money_ledger_shared_default_category(0), 0);
    CHECK_EQ_U64(test, money_ledger_shared_default_category(7), 0);
}

CTEST_SUITE("ledger_names",
    {"every_cell_of_the_combination_table_is_as_listed", t_every_cell_of_the_combination_table_is_as_listed},
    {"kind_names_go_to_values_and_back", t_kind_names_go_to_values_and_back},
    {"category_names_go_to_values_and_back", t_category_names_go_to_values_and_back},
    {"unknown_names_and_values_are_refused", t_unknown_names_and_values_are_refused},
    {"default_categories_follow_the_kind", t_default_categories_follow_the_kind})
