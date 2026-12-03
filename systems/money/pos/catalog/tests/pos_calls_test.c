#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/catalog/tests/pos_kit.h"

enum { CALL_ROWS = 9 };

typedef struct {
    const char *const *names;
    const uint32_t *offsets;
    uint16_t count;
} expected_rows;

static void check_rows(ctest_t *test, const ev_entry *entry, const expected_rows *rows) {
    CHECK_EQ_U64(test, entry->field_count, CALL_ROWS + rows->count);
    for (uint16_t index = 0; index < rows->count && CALL_ROWS + index < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[CALL_ROWS + index].name, rows->names[index]);
        CHECK_EQ_U64(test, entry->fields[CALL_ROWS + index].offset, rows->offsets[index]);
    }
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
}

static void unbounded_after_the_prefix(ctest_t *test, const ev_entry *entry) {
    for (uint16_t index = CALL_ROWS; index < entry->field_count; index++) CHECK(test, !entry->fields[index].bounded);
}

static void t_request_add_carries_price_group_tax_group_unit_and_name(ctest_t *test) {
    static const char *const names[] = {"price_cents", "group", "tax_group", "unit", "name"};
    static const uint32_t offsets[] = {32, 36, 40, 44, 48};
    check_rows(test, &pos_request_add_entry, &(expected_rows){names, offsets, 5});
    CHECK_EQ_U64(test, pos_request_add_entry.fields[CALL_ROWS + 4].count, POS_NAME_BYTES);
    CHECK_EQ_I64(test, pos_request_add_entry.tail, EV_TAIL_NONE);
    unbounded_after_the_prefix(test, &pos_request_add_entry);
}

static void t_request_change_carries_key_price_group_mask_forbid_and_name(ctest_t *test) {
    static const char *const names[] = {"key", "price_cents", "group", "mask", "forbid", "reserved", "name"};
    static const uint32_t offsets[] = {32, 36, 40, 44, 45, 46, 48};
    check_rows(test, &pos_request_change_entry, &(expected_rows){names, offsets, 7});
    unbounded_after_the_prefix(test, &pos_request_change_entry);
}

static void t_request_category_add_carries_order_mask_and_name(ctest_t *test) {
    static const char *const names[] = {"order", "mask", "reserved", "name"};
    static const uint32_t offsets[] = {32, 36, 37, 40};
    check_rows(test, &pos_request_category_add_entry, &(expected_rows){names, offsets, 4});
    unbounded_after_the_prefix(test, &pos_request_category_add_entry);
}

static void t_request_category_change_carries_group_order_mask_and_name(ctest_t *test) {
    static const char *const names[] = {"group", "order", "mask", "reserved", "name"};
    static const uint32_t offsets[] = {32, 36, 38, 39, 40};
    check_rows(test, &pos_request_category_change_entry, &(expected_rows){names, offsets, 5});
    unbounded_after_the_prefix(test, &pos_request_category_change_entry);
}

static void t_request_category_discard_carries_one_group(ctest_t *test) {
    static const char *const names[] = {"group", "reserved"};
    static const uint32_t offsets[] = {32, 36};
    check_rows(test, &pos_request_category_discard_entry, &(expected_rows){names, offsets, 2});
    unbounded_after_the_prefix(test, &pos_request_category_discard_entry);
}

static void t_a_request_takes_any_value_the_handler_may_reject(ctest_t *test) {
    CHECK_EQ_I64(test, pos_kit_with(&pos_request_add_entry, "price_cents", INT32_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(&pos_request_add_entry, "price_cents", INT32_MIN), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(&pos_request_change_entry, "mask", UINT8_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(&pos_request_category_add_entry, "order", UINT32_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(&pos_request_category_change_entry, "order", UINT16_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(&pos_request_category_discard_entry, "group", 0), EVCAT_VALID);
}

static void t_a_request_with_a_bad_call_prefix_is_refused(ctest_t *test) {
    const ev_entry *entry = &pos_request_add_entry;
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.address.system", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.address.slot", CALL_SLOT_MAX + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.ticket.tool", CALL_TOOL_MAX + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.ticket.caller", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.ticket.caller", CALL_CALLER_LOGGED + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.args_bytes", CALL_ARGS_MAX + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.ticket.reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.args_bytes", CALL_ARGS_MAX), EVCAT_VALID);
}

static void t_answered_products_follows_the_call_prefix(ctest_t *test) {
    static const char *const names[] = {"key", "other", "group", "tax_group", "unit", "offset", "text_bytes",
                                        "outcome", "reason", "include_retired", "reserved"};
    static const uint32_t offsets[] = {32, 36, 40, 44, 48, 52, 56, 58, 59, 60, 61};
    const ev_entry *entry = &pos_answered_products_entry;
    CHECK_EQ_U64(test, entry->field_count, CALL_ROWS + 11);
    for (uint16_t index = 0; index < 11 && CALL_ROWS + index < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[CALL_ROWS + index].name, names[index]);
        CHECK_EQ_U64(test, entry->fields[CALL_ROWS + index].offset, offsets[index]);
    }
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_TEXT);
    CHECK_EQ_I64(test, entry->fields[CALL_ROWS + 6].role, EV_TAIL_PART);
    CHECK_EQ_U64(test, entry->tail_max_bytes, POS_ANSWERED_TEXT_MAX);
}

static void t_answered_products_bounds_its_outcome_offset_and_text(ctest_t *test) {
    const ev_entry *entry = &pos_answered_products_entry;
    CHECK_EQ_I64(test, pos_kit_with(entry, "outcome", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "outcome", POS_OUTCOME_DROPPED), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(entry, "outcome", POS_OUTCOME_DROPPED + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "offset", POS_LIST_OFFSET_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(entry, "offset", POS_LIST_OFFSET_MAX + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "text_bytes", POS_ANSWERED_TEXT_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(entry, "text_bytes", POS_ANSWERED_TEXT_MAX + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, pos_kit_with(entry, "reason", POS_REJECT_NOT_DISCARDABLE + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "include_retired", 2), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "key", UINT32_MAX), EVCAT_VALID);
}

static void t_answered_categories_follows_the_call_prefix(ctest_t *test) {
    static const char *const names[] = {"group", "other", "text_bytes", "outcome", "reason", "reserved"};
    static const uint32_t offsets[] = {32, 36, 40, 42, 43, 44};
    const ev_entry *entry = &pos_answered_categories_entry;
    CHECK_EQ_U64(test, entry->field_count, CALL_ROWS + 6);
    for (uint16_t index = 0; index < 6 && CALL_ROWS + index < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[CALL_ROWS + index].name, names[index]);
        CHECK_EQ_U64(test, entry->fields[CALL_ROWS + index].offset, offsets[index]);
    }
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_TEXT);
    CHECK_EQ_I64(test, entry->fields[CALL_ROWS + 2].role, EV_TAIL_PART);
}

static void t_answered_categories_bounds_its_outcome_and_text(ctest_t *test) {
    const ev_entry *entry = &pos_answered_categories_entry;
    CHECK_EQ_I64(test, pos_kit_with(entry, "outcome", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "outcome", POS_OUTCOME_NOT_REMOVABLE), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(entry, "outcome", POS_OUTCOME_NOT_REMOVABLE + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pos_kit_with(entry, "text_bytes", POS_ANSWERED_TEXT_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(entry, "text_bytes", POS_ANSWERED_TEXT_MAX + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, pos_kit_with(entry, "reason", POS_REMOVE_HOLDING), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, pos_kit_with(entry, "call.address.system", 0), EVCAT_OUT_OF_RANGE);
}

static void t_imported_call_is_recorded_only_and_unbounded(ctest_t *test) {
    const ev_entry *entry = &pos_imported_call_entry;
    CHECK_EQ_STR(test, entry->name, "pos.imported_call");
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_RECORDED_ONLY);
    CHECK_EQ_U64(test, entry->field_count, 3);
    CHECK_EQ_STR(test, entry->fields[0].name, "person");
    CHECK_EQ_STR(test, entry->fields[1].name, "toolset");
    CHECK_EQ_STR(test, entry->fields[2].name, "tool");
    CHECK_EQ_I64(test, pos_kit_with(entry, "tool", UINT16_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, pos_kit_with(entry, "person", UINT32_MAX), EVCAT_VALID);
    CHECK(test, !entry->fields[0].bounded && !entry->fields[1].bounded && !entry->fields[2].bounded);
}

static void t_the_outcomes_and_removal_reasons_are_the_ones_the_views_print(ctest_t *test) {
    CHECK_EQ_U64(test, POS_OUTCOME_READ, 1);
    CHECK_EQ_U64(test, POS_OUTCOME_CHANGED, 2);
    CHECK_EQ_U64(test, POS_OUTCOME_UNCHANGED, 3);
    CHECK_EQ_U64(test, POS_OUTCOME_REFUSED, 4);
    CHECK_EQ_U64(test, POS_OUTCOME_BAD_ARGUMENTS, 5);
    CHECK_EQ_U64(test, POS_OUTCOME_BROKEN, 6);
    CHECK_EQ_U64(test, POS_OUTCOME_DROPPED, 7);
    CHECK_EQ_U64(test, POS_OUTCOME_NOT_REMOVABLE, 8);
    CHECK_EQ_U64(test, POS_REMOVE_GONE, 1);
    CHECK_EQ_U64(test, POS_REMOVE_HOLDING, 4);
    CHECK_EQ_U64(test, POS_TOOLS, 10);
}

CTEST_SUITE("pos_calls",
            {"request_add_carries_price_group_tax_group_unit_and_name",
             t_request_add_carries_price_group_tax_group_unit_and_name},
            {"request_change_carries_key_price_group_mask_forbid_and_name",
             t_request_change_carries_key_price_group_mask_forbid_and_name},
            {"request_category_add_carries_order_mask_and_name", t_request_category_add_carries_order_mask_and_name},
            {"request_category_change_carries_group_order_mask_and_name",
             t_request_category_change_carries_group_order_mask_and_name},
            {"request_category_discard_carries_one_group", t_request_category_discard_carries_one_group},
            {"a_request_takes_any_value_the_handler_may_reject", t_a_request_takes_any_value_the_handler_may_reject},
            {"a_request_with_a_bad_call_prefix_is_refused", t_a_request_with_a_bad_call_prefix_is_refused},
            {"answered_products_follows_the_call_prefix", t_answered_products_follows_the_call_prefix},
            {"answered_products_bounds_its_outcome_offset_and_text",
             t_answered_products_bounds_its_outcome_offset_and_text},
            {"answered_categories_follows_the_call_prefix", t_answered_categories_follows_the_call_prefix},
            {"answered_categories_bounds_its_outcome_and_text", t_answered_categories_bounds_its_outcome_and_text},
            {"imported_call_is_recorded_only_and_unbounded", t_imported_call_is_recorded_only_and_unbounded},
            {"the_outcomes_and_removal_reasons_are_the_ones_the_views_print",
             t_the_outcomes_and_removal_reasons_are_the_ones_the_views_print})
