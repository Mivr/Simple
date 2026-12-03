#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/catalog/tests/pos_kit.h"

static void take(ctest_t *test, const ev_entry *entry, const char *name, int64_t value) {
    CHECK_EQ_I64(test, pos_kit_with(entry, name, value), EVCAT_VALID);
}

static void refuse(ctest_t *test, const ev_entry *entry, const char *name, int64_t value) {
    CHECK_EQ_I64(test, pos_kit_with(entry, name, value), EVCAT_OUT_OF_RANGE);
}

static void unbounded(ctest_t *test, const ev_entry *entry, const char *name) {
    const ev_field *field = pos_kit_field(entry, name);
    CHECK(test, field != NULL && !field->bounded);
}

static void ids_from_one(ctest_t *test, const ev_entry *entry, const char *name) {
    refuse(test, entry, name, 0);
    take(test, entry, name, 1);
    take(test, entry, name, UINT32_MAX);
}

static void t_item_set_takes_an_id_up_to_four_groups_and_the_cut_flags(ctest_t *test) {
    const ev_entry *entry = &pos_item_set_entry;
    ids_from_one(test, entry, "key");
    ids_from_one(test, entry, "pos_id");
    take(test, entry, "n_groups", POS_ITEM_GROUPS);
    refuse(test, entry, "n_groups", POS_ITEM_GROUPS + 1);
    take(test, entry, "status", POS_STATUS_DELETED);
    refuse(test, entry, "status", POS_STATUS_DELETED + 1);
    refuse(test, entry, "forbid", 2);
    take(test, entry, "flags", POS_ITEM_SET_FLAGS_ALL);
    refuse(test, entry, "flags", POS_ITEM_SET_FLAGS_ALL + 1);
    unbounded(test, entry, "price_cents");
    unbounded(test, entry, "tax_group");
    unbounded(test, entry, "groups");
}

static void t_item_named_takes_the_cut_and_outside_flags(ctest_t *test) {
    const ev_entry *entry = &pos_item_named_entry;
    ids_from_one(test, entry, "key");
    take(test, entry, "flags", POS_FLAG_NAME_CUT | POS_FLAG_OUTSIDE);
    refuse(test, entry, "flags", POS_ITEM_NAMED_FLAGS_ALL + 1);
    CHECK_EQ_U64(test, entry->fields[3].count, POS_NAME_BYTES);
}

static void t_item_gone_and_item_dropped_name_one_item(ctest_t *test) {
    ids_from_one(test, &pos_item_gone_entry, "key");
    ids_from_one(test, &pos_item_dropped_entry, "key");
    CHECK(test, pos_item_gone_entry.fields == pos_item_dropped_entry.fields);
    CHECK_EQ_I64(test, pos_kit_with(&pos_item_gone_entry, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_group_set_takes_an_id_and_the_name_cut_flag(ctest_t *test) {
    const ev_entry *entry = &pos_group_set_entry;
    ids_from_one(test, entry, "group");
    take(test, entry, "flags", POS_FLAG_NAME_CUT);
    refuse(test, entry, "flags", POS_FLAG_NAME_CUT + 1);
    CHECK_EQ_U64(test, entry->fields[3].count, POS_NAME_BYTES);
}

static void t_group_dropped_names_one_group(ctest_t *test) {
    ids_from_one(test, &pos_group_dropped_entry, "group");
    CHECK_EQ_I64(test, pos_kit_with(&pos_group_dropped_entry, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_change_set_takes_ids_the_two_kinds_and_the_four_fields(ctest_t *test) {
    const ev_entry *entry = &pos_change_set_entry;
    ids_from_one(test, entry, "change");
    ids_from_one(test, entry, "key");
    refuse(test, entry, "kind", 0);
    take(test, entry, "kind", POS_CHANGE_UPDATE);
    refuse(test, entry, "kind", POS_CHANGE_UPDATE + 1);
    take(test, entry, "mask", POS_FIELDS_ALL);
    refuse(test, entry, "mask", POS_FIELDS_ALL + 1);
    refuse(test, entry, "forbid", 2);
    unbounded(test, entry, "rev");
    unbounded(test, entry, "price_cents");
    unbounded(test, entry, "group");
}

static void t_change_named_and_change_failed_name_a_change(ctest_t *test) {
    ids_from_one(test, &pos_change_named_entry, "change");
    ids_from_one(test, &pos_change_failed_entry, "change");
    CHECK_EQ_U64(test, pos_change_failed_entry.fields[2].count, POS_REASON_BYTES);
    CHECK_EQ_U64(test, pos_change_named_entry.fields[2].count, POS_NAME_BYTES);
}

static void t_change_applied_takes_done_or_still_waiting(ctest_t *test) {
    const ev_entry *entry = &pos_change_applied_entry;
    ids_from_one(test, entry, "change");
    ids_from_one(test, entry, "key");
    refuse(test, entry, "outcome", 0);
    take(test, entry, "outcome", POS_APPLIED_STILL_WAITING);
    refuse(test, entry, "outcome", POS_APPLIED_STILL_WAITING + 1);
    unbounded(test, entry, "pos_id");
}

static void t_rejected_names_an_old_command_number_and_an_old_reason(ctest_t *test) {
    const ev_entry *entry = &pos_rejected_entry;
    refuse(test, entry, "command", 0x06FF);
    take(test, entry, "command", 0x0700);
    take(test, entry, "command", 0x070F);
    refuse(test, entry, "command", 0x0710);
    refuse(test, entry, "reason", 0);
    take(test, entry, "reason", POS_REJECT_NOT_DISCARDABLE);
    refuse(test, entry, "reason", POS_REJECT_NOT_DISCARDABLE + 1);
    unbounded(test, entry, "key");
    unbounded(test, entry, "other");
    unbounded(test, entry, "change");
}

static void t_the_command_numbers_are_the_old_event_ids(ctest_t *test) {
    CHECK_EQ_U64(test, POS_COMMAND_PUT_ITEM, 0x0700);
    CHECK_EQ_U64(test, POS_COMMAND_CHANGE_DONE, 0x0704);
    CHECK_EQ_U64(test, POS_COMMAND_REQUEST_ADD, 0x0706);
    CHECK_EQ_U64(test, POS_COMMAND_REQUEST_CHANGE, 0x0707);
    CHECK_EQ_U64(test, POS_COMMAND_PUT_CATEGORY, 0x0708);
    CHECK_EQ_U64(test, POS_COMMAND_CATEGORY_REFUSED, 0x070C);
    CHECK_EQ_U64(test, POS_COMMAND_REQUEST_CATEGORY_DISCARD, 0x070F);
    CHECK_EQ_U64(test, POS_REJECT_ITEMS_FULL, 1);
    CHECK_EQ_U64(test, POS_REJECT_ID_TAKEN, 17);
    CHECK_EQ_U64(test, POS_REJECT_CATEGORY_LOCKED, 18);
    CHECK_EQ_U64(test, POS_REJECT_NOT_DISCARDABLE, 23);
}

static void t_category_set_takes_an_id_and_the_two_cut_marks(ctest_t *test) {
    const ev_entry *entry = &pos_category_set_entry;
    ids_from_one(test, entry, "group");
    take(test, entry, "flags", POS_CATEGORY_SET_FLAGS_ALL);
    refuse(test, entry, "flags", POS_CATEGORY_SET_FLAGS_ALL + 1);
    unbounded(test, entry, "order");
    unbounded(test, entry, "stand");
    CHECK_EQ_U64(test, entry->fields[5].count, POS_STAND_BYTES);
}

static void t_category_gone_and_category_dropped_name_one_group(ctest_t *test) {
    ids_from_one(test, &pos_category_gone_entry, "group");
    ids_from_one(test, &pos_category_dropped_entry, "group");
    CHECK(test, pos_category_gone_entry.fields == pos_category_dropped_entry.fields);
}

static void t_category_change_set_takes_an_order_up_to_9999(ctest_t *test) {
    const ev_entry *entry = &pos_category_change_set_entry;
    ids_from_one(test, entry, "change");
    ids_from_one(test, entry, "group");
    take(test, entry, "order", POS_CATEGORY_ORDER_MAX);
    refuse(test, entry, "order", POS_CATEGORY_ORDER_MAX + 1);
    refuse(test, entry, "kind", 0);
    refuse(test, entry, "kind", POS_CHANGE_UPDATE + 1);
    take(test, entry, "mask", POS_CATEGORY_FIELDS_ALL);
    refuse(test, entry, "mask", POS_CATEGORY_FIELDS_ALL + 1);
}

static void t_category_applied_and_category_failed_follow_the_change(ctest_t *test) {
    const ev_entry *entry = &pos_category_applied_entry;
    ids_from_one(test, entry, "change");
    ids_from_one(test, entry, "group");
    refuse(test, entry, "outcome", 0);
    refuse(test, entry, "outcome", POS_APPLIED_STILL_WAITING + 1);
    unbounded(test, entry, "pos_group");
    ids_from_one(test, &pos_category_failed_entry, "change");
    CHECK_EQ_U64(test, pos_category_failed_entry.fields[2].count, POS_REASON_BYTES);
}

CTEST_SUITE("pos_facts",
            {"item_set_takes_an_id_up_to_four_groups_and_the_cut_flags",
             t_item_set_takes_an_id_up_to_four_groups_and_the_cut_flags},
            {"item_named_takes_the_cut_and_outside_flags", t_item_named_takes_the_cut_and_outside_flags},
            {"item_gone_and_item_dropped_name_one_item", t_item_gone_and_item_dropped_name_one_item},
            {"group_set_takes_an_id_and_the_name_cut_flag", t_group_set_takes_an_id_and_the_name_cut_flag},
            {"group_dropped_names_one_group", t_group_dropped_names_one_group},
            {"change_set_takes_ids_the_two_kinds_and_the_four_fields",
             t_change_set_takes_ids_the_two_kinds_and_the_four_fields},
            {"change_named_and_change_failed_name_a_change", t_change_named_and_change_failed_name_a_change},
            {"change_applied_takes_done_or_still_waiting", t_change_applied_takes_done_or_still_waiting},
            {"rejected_names_an_old_command_number_and_an_old_reason",
             t_rejected_names_an_old_command_number_and_an_old_reason},
            {"the_command_numbers_are_the_old_event_ids", t_the_command_numbers_are_the_old_event_ids},
            {"category_set_takes_an_id_and_the_two_cut_marks", t_category_set_takes_an_id_and_the_two_cut_marks},
            {"category_gone_and_category_dropped_name_one_group", t_category_gone_and_category_dropped_name_one_group},
            {"category_change_set_takes_an_order_up_to_9999", t_category_change_set_takes_an_order_up_to_9999},
            {"category_applied_and_category_failed_follow_the_change",
             t_category_applied_and_category_failed_follow_the_change})
