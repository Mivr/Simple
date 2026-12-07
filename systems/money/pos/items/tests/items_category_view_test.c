#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

enum { ORDER_COCKTAILS = 3, ORDER_HOT = 7, ORDER_SOFT = 1, SNACKS = 12, STAND = 2 };

static const uint32_t FIRST_LOCAL = 0x80000001u;
static const uint32_t SECOND_LOCAL = 0x80000002u;

static uint32_t groups[POS_GROUPS_CAP];

static bool list(uint32_t group, int32_t order) {
    pos_category_set set = {.group = group, .order = order};
    return items_bench_fold(POS_CATEGORY_SET, &set, sizeof set);
}

static bool listed(void) {
    return items_bench_open_menu() && list(BENCH_COCKTAILS, ORDER_COCKTAILS) && list(BENCH_HOT, ORDER_HOT) &&
           list(BENCH_SOFT, ORDER_SOFT);
}

static bool category_change(const pos_category_change_set *set) {
    return items_bench_fold(POS_CATEGORY_CHANGE_SET, set, sizeof *set);
}

static bool add_ordered(uint32_t change, uint32_t group, const char *name, uint16_t order) {
    pos_category_change_set set = {.change = change, .rev = 1, .group = group, .kind = POS_CHANGE_ADD,
                                   .mask = POS_CATEGORY_FIELDS_ALL, .order = order};
    bench_copy(set.name, sizeof set.name, name);
    return category_change(&set);
}

static bool refused(uint32_t change, const char *reason) {
    pos_failure fact = {.change = change, .rev = 1};
    bench_copy(fact.reason, sizeof fact.reason, reason);
    return items_bench_fold(POS_CATEGORY_FAILED, &fact, sizeof fact);
}

static bool cut_name(uint32_t group, const char *name) {
    pos_group set = {.group = group, .flags = POS_FLAG_NAME_CUT};
    bench_copy(set.name, sizeof set.name, name);
    return items_bench_fold(POS_GROUP_SET, &set, sizeof set);
}

static const items_category_info *info_of(uint32_t group) {
    static items_category_info info;
    memset(&info, 0, sizeof info);
    (void)items_category_describe(items_bench_menu(), group, &info);
    return &info;
}

static int32_t order_of(uint32_t group) {
    return info_of(group)->order;
}

static bool named(uint32_t group, const char *name) {
    return items_bench_is(info_of(group)->name, name);
}

static void t_a_waiting_change_overlays_name_and_order(ctest_t *test) {
    pos_category_change_set change = {.change = 1, .rev = 2, .group = BENCH_HOT, .kind = POS_CHANGE_UPDATE,
                                      .mask = POS_CATEGORY_FIELD_NAME | POS_CATEGORY_FIELD_ORDER, .order = 12};
    items_group_info info;
    bench_copy(change.name, sizeof change.name, "Топли");
    CHECK(test, listed());
    CHECK(test, cut_name(BENCH_HOT, "Hot drinks and every tea"));
    CHECK_EQ_U64(test, info_of(BENCH_HOT)->name_flags, POS_FLAG_NAME_CUT);
    CHECK(test, category_change(&change));
    CHECK(test, named(BENCH_HOT, "Топли"));
    CHECK_EQ_U64(test, info_of(BENCH_HOT)->name_flags, 0);
    CHECK_EQ_I64(test, order_of(BENCH_HOT), 12);
    CHECK(test, items_bench_is(items_group_name(items_bench_menu(), BENCH_HOT), "Топли"));
    CHECK(test, items_group_describe(items_bench_menu(), BENCH_HOT, &info));
    CHECK(test, items_bench_is(info.name, "Топли"));
    CHECK_EQ_U64(test, info.flags, 0);
    CHECK_EQ_U64(test, items_group_by_name(items_bench_menu(), core_str_from_cstr("топли")), BENCH_HOT);
    CHECK_EQ_U64(test, items_group_by_name(items_bench_menu(), core_str_from_cstr("Hot drinks and every tea")), 0);
}

static void t_a_failed_update_is_not_overlaid_but_a_local_failed_add_is(ctest_t *test) {
    pos_category_change_set rename = {.change = 1, .rev = 1, .group = BENCH_HOT, .kind = POS_CHANGE_UPDATE,
                                      .mask = POS_CATEGORY_FIELD_NAME};
    bench_copy(rename.name, sizeof rename.name, "Топли");
    CHECK(test, listed());
    CHECK(test, category_change(&rename));
    CHECK(test, refused(1, "Locked"));
    CHECK(test, named(BENCH_HOT, "Hot drinks"));
    CHECK_EQ_I64(test, order_of(BENCH_HOT), ORDER_HOT);
    CHECK_EQ_U64(test, info_of(BENCH_HOT)->sync, ITEMS_SYNC_FAILED);
    CHECK(test, items_bench_is(info_of(BENCH_HOT)->reason, "Locked"));
    CHECK(test, add_ordered(2, FIRST_LOCAL, "Ядки", 5));
    CHECK(test, refused(2, "Server error"));
    CHECK(test, named(FIRST_LOCAL, "Ядки"));
    CHECK_EQ_I64(test, order_of(FIRST_LOCAL), 5);
    CHECK(test, info_of(FIRST_LOCAL)->order_known);
}

static void t_order_and_stand_are_known_only_from_the_list(ctest_t *test) {
    pos_category_set set = {.group = BENCH_COCKTAILS, .order = 4, .stand = STAND, .flags = POS_CATEGORY_FLAG_EXTRAS};
    bench_copy(set.stand_name, sizeof set.stand_name, "Бар 1");
    CHECK(test, items_bench_open_menu());
    CHECK(test, !info_of(BENCH_COCKTAILS)->order_known);
    CHECK_EQ_U64(test, info_of(BENCH_COCKTAILS)->sync, ITEMS_SYNC_NONE);
    CHECK_EQ_U64(test, info_of(BENCH_COCKTAILS)->stand_name.len, 0);
    CHECK(test, items_bench_fold(POS_CATEGORY_SET, &set, sizeof set));
    CHECK(test, info_of(BENCH_COCKTAILS)->order_known);
    CHECK_EQ_I64(test, order_of(BENCH_COCKTAILS), 4);
    CHECK_EQ_U64(test, info_of(BENCH_COCKTAILS)->stand, STAND);
    CHECK(test, items_bench_is(info_of(BENCH_COCKTAILS)->stand_name, "Бар 1"));
    CHECK_EQ_U64(test, info_of(BENCH_COCKTAILS)->sync, ITEMS_SYNC_ON_POS);
    CHECK(test, items_bench_category_add(1, 1, "Ядки"));
    CHECK(test, info_of(FIRST_LOCAL)->order_known);
    CHECK_EQ_I64(test, order_of(FIRST_LOCAL), 0);
}

static bool add_deleted_and_retired_items(void) {
    static pos_put_item deleted;
    static pos_put_item retired;
    deleted = bench_item(50, 50, 300, BENCH_SOFT);
    retired = bench_item(51, 51, 300, BENCH_SOFT);
    deleted.status = POS_STATUS_DELETED;
    retired.forbid = 1;
    return bench_put_item(&deleted) == EVTEST_OK && bench_put_item(&retired) == EVTEST_OK;
}

static void t_counts_split_by_sale_and_skip_gone_items(ctest_t *test) {
    items_category_info info;
    CHECK(test, listed());
    CHECK(test, add_deleted_and_retired_items());
    CHECK_EQ_I64(test, bench_put_group(SNACKS, "Ядки"), EVTEST_OK);
    info = *info_of(BENCH_SOFT);
    CHECK_EQ_U64(test, info.on_sale, 1);
    CHECK_EQ_U64(test, info.retired, 1);
    CHECK_EQ_U64(test, info.deleted, 1);
    CHECK(test, !info.empty);
    CHECK_EQ_U64(test, info.tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, info.unit, BENCH_UNIT);
    CHECK(test, info_of(SNACKS)->empty);
    CHECK_EQ_I64(test, bench_pull_complete(BENCH_ESPRESSO, 3), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 4);
    CHECK_EQ_U64(test, info_of(BENCH_COCKTAILS)->on_sale, 1);
    info = *info_of(BENCH_SOFT);
    CHECK_EQ_U64(test, info.on_sale + info.retired + info.deleted, 0);
    CHECK(test, info.empty);
}

static void t_a_local_category_has_no_defaults_and_counts_waiting_products(ctest_t *test) {
    pos_change_set add = bench_change_fact(1, 5, POS_CHANGE_ADD, POS_FIELDS_ALL);
    items_category_info info;
    CHECK(test, listed());
    CHECK(test, items_bench_category_add(1, 1, "Ядки"));
    add.group = FIRST_LOCAL;
    add.price_cents = 450;
    add.tax_group = BENCH_TAX;
    add.unit = BENCH_UNIT;
    CHECK(test, bench_change_set_fact(&add) && bench_change_named(1, "Бадеми"));
    info = *info_of(FIRST_LOCAL);
    CHECK_EQ_U64(test, info.on_sale, 1);
    CHECK(test, !info.empty);
    CHECK_EQ_U64(test, info.tax_group, 0);
    CHECK_EQ_U64(test, info.unit, 0);
    CHECK_EQ_U64(test, info.change, 1);
    CHECK_EQ_U64(test, info.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, info.mask, POS_CATEGORY_FIELD_NAME);
}

static void t_change_counts_cover_waiting_and_failed_category_changes(ctest_t *test) {
    uint32_t waiting = 9, failed = 9;
    CHECK(test, listed());
    CHECK(test, items_bench_category_add(1, 1, "Ядки"));
    CHECK(test, items_bench_category_add(2, 2, "Сирена"));
    CHECK(test, refused(1, "x"));
    items_category_change_counts(items_bench_menu(), &waiting, &failed);
    CHECK_EQ_U64(test, waiting, 1);
    CHECK_EQ_U64(test, failed, 1);
    items_change_counts(items_bench_menu(), &waiting, &failed);
    CHECK_EQ_U64(test, waiting, 0);
    CHECK_EQ_U64(test, failed, 0);
    items_category_change_counts(NULL, &waiting, &failed);
    CHECK_EQ_U64(test, waiting + failed, 0);
    items_category_change_counts(items_bench_menu(), NULL, NULL);
}

static void t_group_by_name_skips_gone_and_list_holds_every_slot(ctest_t *test) {
    pos_group_id gone = {.group = BENCH_SOFT};
    CHECK(test, listed());
    CHECK(test, items_bench_category_add(1, 1, "Ядки"));
    CHECK(test, items_bench_category_add(2, 2, "Аперитиви"));
    CHECK(test, items_bench_fold(POS_CATEGORY_GONE, &gone, sizeof gone));
    CHECK_EQ_U64(test, items_group_by_name(items_bench_menu(), core_str_from_cstr("безалкохолни")), 0);
    CHECK_EQ_U64(test, items_group_by_name(items_bench_menu(), core_str_from_cstr("ядки")), FIRST_LOCAL);
    CHECK_EQ_U64(test, items_group_list(items_bench_menu(), groups, POS_GROUPS_CAP), 5);
    CHECK_EQ_U64(test, groups[0], BENCH_HOT);
    CHECK_EQ_U64(test, groups[1], SECOND_LOCAL);
    CHECK_EQ_U64(test, groups[2], BENCH_SOFT);
    CHECK_EQ_U64(test, groups[3], BENCH_COCKTAILS);
    CHECK_EQ_U64(test, groups[4], FIRST_LOCAL);
}

static void t_category_selectors_refuse_null_and_zero_inputs(ctest_t *test) {
    items_category_info info;
    CHECK(test, listed());
    CHECK(test, items_bench_category_add(1, 1, "Ядки"));
    CHECK(test, !items_category_describe(NULL, BENCH_HOT, &info));
    CHECK(test, !items_category_describe(items_bench_menu(), 0, &info));
    CHECK(test, !items_category_describe(items_bench_menu(), BENCH_HOT, NULL));
    CHECK(test, !items_category_describe(items_bench_menu(), SNACKS, &info));
    CHECK_EQ_U64(test, items_category_of_key(NULL, 1), 0);
    CHECK_EQ_U64(test, items_category_of_key(items_bench_menu(), 0), 0);
    CHECK_EQ_U64(test, items_category_of_key(items_bench_menu(), 1), FIRST_LOCAL);
    CHECK(test, items_group_is_local(POS_GROUP_LOCAL));
    CHECK(test, items_group_is_local(UINT32_MAX));
    CHECK(test, !items_group_is_local(0x7FFFFFFFu));
}

CTEST_SUITE("items_category_view",
    {"a_waiting_change_overlays_name_and_order", t_a_waiting_change_overlays_name_and_order},
    {"a_failed_update_is_not_overlaid_but_a_local_failed_add_is",
     t_a_failed_update_is_not_overlaid_but_a_local_failed_add_is},
    {"order_and_stand_are_known_only_from_the_list", t_order_and_stand_are_known_only_from_the_list},
    {"counts_split_by_sale_and_skip_gone_items", t_counts_split_by_sale_and_skip_gone_items},
    {"a_local_category_has_no_defaults_and_counts_waiting_products",
     t_a_local_category_has_no_defaults_and_counts_waiting_products},
    {"change_counts_cover_waiting_and_failed_category_changes",
     t_change_counts_cover_waiting_and_failed_category_changes},
    {"group_by_name_skips_gone_and_list_holds_every_slot", t_group_by_name_skips_gone_and_list_holds_every_slot},
    {"category_selectors_refuse_null_and_zero_inputs", t_category_selectors_refuse_null_and_zero_inputs})
