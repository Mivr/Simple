#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

enum { FIRST_GROUP = 100, SNACKS = 60 };

static void check_refused(ctest_t *test, uint8_t reason, uint32_t group) {
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_rejected(0).reason, reason);
    CHECK_EQ_U64(test, items_bench_rejected(0).command, POS_COMMAND_PUT_GROUP);
    CHECK_EQ_U64(test, items_bench_rejected(0).other, group);
    CHECK_EQ_U64(test, items_bench_rejected(0).pos_id, 0);
}

static bool fill_groups(uint32_t count) {
    items_menu *image = items_bench_image();
    if (!items_bench_open()) return false;
    for (uint32_t slot = 0; slot < count; slot++) image->groups[slot].group = FIRST_GROUP + slot;
    image->n_groups = count;
    image->items[0] = (items_item){.key = 1, .pos_id = 1, .groups = {FIRST_GROUP}, .n_groups = 1, .flags = POS_FLAG_PULLED};
    image->changes[0] = (items_change){.change = 1, .rev = 1, .key = 1, .group = FIRST_GROUP + 1u,
                                       .kind = POS_CHANGE_UPDATE, .state = POS_STATE_WAITING, .mask = POS_FIELD_GROUP};
    image->n_items = 1;
    image->n_changes = 1;
    image->next_key = 2;
    image->next_change = 2;
    return items_bench_preset_image();
}

static uint32_t dropped_group(void) {
    pos_group_id dropped = {.group = 0};
    if (items_bench_kind(0) == POS_GROUP_DROPPED) memcpy(&dropped, items_bench_payload(0), sizeof dropped);
    return dropped.group;
}

static void t_group_put_rejects_bad_commands_and_names_and_sets_changes(ctest_t *test) {
    pos_group put = {.group = 12, .flags = POS_FLAG_GONE};
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_group(0, "Нищо"), EVTEST_OK);
    check_refused(test, POS_REJECT_BAD_COMMAND, 0);
    CHECK_EQ_I64(test, bench_put_group_raw(&put), EVTEST_OK);
    check_refused(test, POS_REJECT_BAD_COMMAND, 12);
    CHECK_EQ_I64(test, bench_put_group(12, "\xF8\x88\x80\x80"), EVTEST_OK);
    check_refused(test, POS_REJECT_BAD_NAME, 12);
    CHECK_EQ_I64(test, bench_put_group(BENCH_HOT, "Топли напитки"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_GROUP_SET);
    CHECK(test, items_bench_is(items_group_name(items_bench_menu(), BENCH_HOT), "Топли напитки"));
}

static void t_item_group_put_binds_and_is_ignored_once_listed(ctest_t *test) {
    pos_category_set listing = {.group = BENCH_HOT, .order = 3};
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_group(BENCH_HOT, "Топли напитки"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_GROUP_SET);
    CHECK(test, items_bench_fold(POS_CATEGORY_SET, &listing, sizeof listing));
    CHECK_EQ_I64(test, bench_put_group(BENCH_HOT, "Hot drinks"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
    CHECK(test, items_bench_is(items_group_name(items_bench_menu(), BENCH_HOT), "Топли напитки"));
    CHECK(test, items_bench_category_add(1, 1, "Ядки"));
    CHECK_EQ_I64(test, bench_put_group(SNACKS, "ЯДКИ"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 2);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_CATEGORY_APPLIED);
    CHECK_EQ_U64(test, items_bench_kind(1), POS_GROUP_SET);
    CHECK_EQ_U64(test, items_category_of_key(items_bench_menu(), 1), SNACKS);
}

static void t_item_and_group_puts_refuse_local_ids(ctest_t *test) {
    pos_put_item put = bench_item(60, 60, 300, POS_GROUP_LOCAL + 1u);
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_group(POS_GROUP_LOCAL + 1u, "Ядки"), EVTEST_OK);
    check_refused(test, POS_REJECT_BAD_COMMAND, POS_GROUP_LOCAL + 1u);
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_rejected(0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, items_bench_rejected(0).pos_id, 60);
}

static void t_the_64th_group_fits_and_the_65th_is_groups_full(ctest_t *test) {
    CHECK(test, fill_groups(POS_GROUPS_CAP - 1u));
    CHECK_EQ_I64(test, bench_put_group(500, "Последна"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_menu()->n_groups, POS_GROUPS_CAP);
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) items_bench_image()->categories.entries[slot].change = slot + 1u;
    memcpy(items_bench_image()->groups, items_bench_menu()->groups, sizeof items_bench_image()->groups);
    items_bench_image()->n_groups = POS_GROUPS_CAP;
    CHECK(test, items_bench_preset_image());
    CHECK_EQ_I64(test, bench_put_group(501, "Излишна"), EVTEST_OK);
    check_refused(test, POS_REJECT_GROUPS_FULL, 501);
    CHECK_EQ_U64(test, items_bench_menu()->n_groups, POS_GROUPS_CAP);
    CHECK_EQ_I64(test, bench_put_group(FIRST_GROUP + 3u, "Преименувана"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_GROUP_SET);
}

static void t_a_full_group_table_evicts_the_lowest_unreferenced_group(ctest_t *test) {
    CHECK(test, fill_groups(POS_GROUPS_CAP));
    CHECK_EQ_I64(test, bench_put_group(500, "Нова"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 2);
    CHECK_EQ_U64(test, dropped_group(), FIRST_GROUP + 2u);
    CHECK_EQ_U64(test, items_bench_kind(1), POS_GROUP_SET);
    CHECK(test, items_bench_is(items_group_name(items_bench_menu(), 500), "Нова"));
    CHECK_EQ_U64(test, items_group_name(items_bench_menu(), FIRST_GROUP + 2u).len, 0);
}

static void t_the_put_group_of_items_evicts_by_the_same_rule(ctest_t *test) {
    items_category_info info;
    CHECK(test, fill_groups(POS_GROUPS_CAP));
    items_bench_image()->categories.entries[10].flags = POS_CATEGORY_FLAG_GONE;
    CHECK(test, items_bench_preset_image());
    CHECK_EQ_I64(test, bench_put_group(500, "Нова"), EVTEST_OK);
    CHECK_EQ_U64(test, dropped_group(), FIRST_GROUP + 10u);
    CHECK(test, !items_category_describe(items_bench_menu(), FIRST_GROUP + 10u, &info));
}

static void t_eviction_never_takes_a_local_category_or_one_with_a_change(ctest_t *test) {
    CHECK(test, fill_groups(POS_GROUPS_CAP));
    items_bench_image()->categories.entries[2].change = 7;
    items_bench_image()->categories.entries[3].flags = POS_CATEGORY_FLAG_LOCAL;
    CHECK(test, items_bench_preset_image());
    CHECK_EQ_I64(test, bench_put_group(500, "Нова"), EVTEST_OK);
    CHECK_EQ_U64(test, dropped_group(), FIRST_GROUP + 4u);
}

CTEST_SUITE("items_group",
    {"group_put_rejects_bad_commands_and_names_and_sets_changes",
     t_group_put_rejects_bad_commands_and_names_and_sets_changes},
    {"item_group_put_binds_and_is_ignored_once_listed", t_item_group_put_binds_and_is_ignored_once_listed},
    {"item_and_group_puts_refuse_local_ids", t_item_and_group_puts_refuse_local_ids},
    {"the_64th_group_fits_and_the_65th_is_groups_full", t_the_64th_group_fits_and_the_65th_is_groups_full},
    {"a_full_group_table_evicts_the_lowest_unreferenced_group",
     t_a_full_group_table_evicts_the_lowest_unreferenced_group},
    {"the_put_group_of_items_evicts_by_the_same_rule", t_the_put_group_of_items_evicts_by_the_same_rule},
    {"eviction_never_takes_a_local_category_or_one_with_a_change",
     t_eviction_never_takes_a_local_category_or_one_with_a_change})
