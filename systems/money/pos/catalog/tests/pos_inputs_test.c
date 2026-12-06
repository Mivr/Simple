#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/catalog/tests/pos_kit.h"

typedef struct expected_rows {
    const char *const *names;
    const uint32_t *offsets;
    uint16_t count;
} expected_rows;

static void check_layout(ctest_t *test, const ev_entry *entry, const expected_rows *rows) {
    CHECK_EQ_U64(test, entry->field_count, rows->count);
    for (uint16_t index = 0; index < rows->count && index < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[index].name, rows->names[index]);
        CHECK_EQ_U64(test, entry->fields[index].offset, rows->offsets[index]);
        CHECK(test, !entry->fields[index].bounded);
    }
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
}

static void t_put_item_is_the_old_put_item(ctest_t *test) {
    static const char *const names[] = {"pos_id", "prev_pos_id", "price_cents", "tax_group", "unit", "groups",
                                        "n_groups", "status", "forbid", "flags", "inv", "reserved"};
    static const uint32_t offsets[] = {0, 4, 8, 12, 16, 20, 36, 37, 38, 39, 40, 60};
    check_layout(test, &pos_put_item_entry, &(expected_rows){names, offsets, 12});
    CHECK_EQ_U64(test, pos_put_item_entry.fields[5].count, POS_ITEM_GROUPS);
    CHECK_EQ_U64(test, pos_put_item_entry.fields[10].count, POS_INV_BYTES);
}

static void t_put_item_name_is_the_old_put_name(ctest_t *test) {
    static const char *const names[] = {"pos_id", "flags", "reserved", "name"};
    static const uint32_t offsets[] = {0, 4, 5, 8};
    check_layout(test, &pos_put_item_name_entry, &(expected_rows){names, offsets, 4});
    CHECK_EQ_U64(test, pos_put_item_name_entry.fields[3].count, POS_NAME_BYTES);
}

static void t_put_group_and_put_category_name_share_the_group_layout(ctest_t *test) {
    static const char *const names[] = {"group", "flags", "reserved", "name"};
    static const uint32_t offsets[] = {0, 4, 5, 8};
    check_layout(test, &pos_put_group_entry, &(expected_rows){names, offsets, 4});
    check_layout(test, &pos_put_category_name_entry, &(expected_rows){names, offsets, 4});
    CHECK(test, pos_put_group_entry.fields == pos_put_category_name_entry.fields);
}

static void t_pull_complete_and_categories_complete_hold_a_last_id_and_a_count(ctest_t *test) {
    static const char *const pull[] = {"last_pos_id", "count"};
    static const char *const categories[] = {"last_group", "count"};
    static const uint32_t offsets[] = {0, 4};
    check_layout(test, &pos_pull_complete_entry, &(expected_rows){pull, offsets, 2});
    check_layout(test, &pos_categories_complete_entry, &(expected_rows){categories, offsets, 2});
}

static void t_put_category_is_the_old_put_category(ctest_t *test) {
    static const char *const names[] = {"group", "prev_group", "order", "stand", "flags", "reserved", "stand_name"};
    static const uint32_t offsets[] = {0, 4, 8, 12, 16, 17, 20};
    check_layout(test, &pos_put_category_entry, &(expected_rows){names, offsets, 7});
    CHECK_EQ_I64(test, pos_put_category_entry.fields[2].scalar, EV_I32);
    CHECK_EQ_U64(test, pos_put_category_entry.fields[6].count, POS_STAND_BYTES);
}

static void t_the_done_inputs_hold_the_change_its_revision_and_the_outside_id(ctest_t *test) {
    static const char *const change[] = {"change", "rev", "pos_id", "reserved"};
    static const char *const category[] = {"change", "rev", "group", "reserved"};
    static const uint32_t offsets[] = {0, 4, 8, 12};
    check_layout(test, &pos_change_done_entry, &(expected_rows){change, offsets, 4});
    check_layout(test, &pos_category_done_entry, &(expected_rows){category, offsets, 4});
}

static void t_the_refused_inputs_share_the_failure_layout(ctest_t *test) {
    static const char *const names[] = {"change", "rev", "reason"};
    static const uint32_t offsets[] = {0, 4, 8};
    check_layout(test, &pos_change_refused_entry, &(expected_rows){names, offsets, 3});
    check_layout(test, &pos_category_refused_entry, &(expected_rows){names, offsets, 3});
    CHECK_EQ_U64(test, pos_change_refused_entry.fields[2].count, POS_REASON_BYTES);
    CHECK(test, pos_change_refused_entry.fields == pos_category_refused_entry.fields);
}

static void t_an_input_takes_any_value_the_handler_may_reject(ctest_t *test) {
    for (uint16_t index = 0; index < POS_INPUTS; index++) {
        const ev_entry *entry = pos_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            if (entry->fields[field].role == EV_RESERVED || entry->fields[field].scalar == EV_CHAR) continue;
            CHECK_EQ_I64(test, pos_kit_with(entry, entry->fields[field].name, pos_kit_scalar_max(entry->fields[field].scalar)),
                         EVCAT_VALID);
            CHECK_EQ_I64(test, pos_kit_with(entry, entry->fields[field].name, pos_kit_scalar_min(entry->fields[field].scalar)),
                         EVCAT_VALID);
        }
    }
}

static void t_a_nonzero_reserved_byte_is_refused_in_an_input(ctest_t *test) {
    CHECK_EQ_I64(test, pos_kit_with(&pos_put_item_entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, pos_kit_with(&pos_put_item_name_entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, pos_kit_with(&pos_put_category_entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, pos_kit_with(&pos_change_done_entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, pos_kit_with(&pos_category_done_entry, "reserved", 1), EVCAT_NOT_ZERO);
}

CTEST_SUITE("pos_inputs",
            {"put_item_is_the_old_put_item", t_put_item_is_the_old_put_item},
            {"put_item_name_is_the_old_put_name", t_put_item_name_is_the_old_put_name},
            {"put_group_and_put_category_name_share_the_group_layout",
             t_put_group_and_put_category_name_share_the_group_layout},
            {"pull_complete_and_categories_complete_hold_a_last_id_and_a_count",
             t_pull_complete_and_categories_complete_hold_a_last_id_and_a_count},
            {"put_category_is_the_old_put_category", t_put_category_is_the_old_put_category},
            {"the_done_inputs_hold_the_change_its_revision_and_the_outside_id",
             t_the_done_inputs_hold_the_change_its_revision_and_the_outside_id},
            {"the_refused_inputs_share_the_failure_layout", t_the_refused_inputs_share_the_failure_layout},
            {"an_input_takes_any_value_the_handler_may_reject", t_an_input_takes_any_value_the_handler_may_reject},
            {"a_nonzero_reserved_byte_is_refused_in_an_input", t_a_nonzero_reserved_byte_is_refused_in_an_input})
