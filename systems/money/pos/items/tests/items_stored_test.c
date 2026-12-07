#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

enum { ABSENT = 9999, FIRST_GROUP = 100 };

static items_menu before;

static void fill_everything(items_menu *image) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        image->items[slot] = (items_item){.key = slot + 1u, .pos_id = slot + 1u, .groups = {FIRST_GROUP},
                                          .n_groups = 1, .flags = POS_FLAG_PULLED};
    }
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) image->groups[slot].group = FIRST_GROUP + slot;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        image->changes[slot] = (items_change){.change = slot + 1u, .key = slot + 1u, .rev = 1,
                                              .kind = POS_CHANGE_UPDATE, .state = POS_STATE_WAITING};
    }
    image->n_items = POS_ITEMS_CAP;
    image->n_groups = POS_GROUPS_CAP;
    image->n_changes = POS_CHANGES_CAP;
    image->next_key = POS_ITEMS_CAP + 1u;
    image->next_change = POS_CHANGES_CAP + 1u;
}

typedef struct stored_record {
    uint16_t kind;
    const void *payload;
    uint32_t bytes;
} stored_record;

static const pos_key absent_key = {.key = ABSENT};
static const pos_group_id absent_group = {.group = ABSENT};
static const pos_change_named absent_name = {.change = ABSENT, .name = "Друго"};
static const pos_failure absent_failure = {.change = ABSENT, .rev = 1, .reason = "Друго"};
static const pos_change_applied absent_change = {.change = ABSENT, .rev = 1, .key = 1, .pos_id = 5,
                                                 .outcome = POS_APPLIED_DONE};
static const pos_change_applied absent_change_key = {.change = 1, .rev = 1, .key = ABSENT, .pos_id = 5,
                                                     .outcome = POS_APPLIED_DONE};
static const pos_category_applied absent_category = {.change = ABSENT, .rev = 1, .group = ABSENT, .pos_group = 70,
                                                     .outcome = POS_APPLIED_DONE};

static const stored_record absent_records[] = {
    {POS_ITEM_GONE, &absent_key, sizeof absent_key},
    {POS_ITEM_DROPPED, &absent_key, sizeof absent_key},
    {POS_GROUP_DROPPED, &absent_group, sizeof absent_group},
    {POS_CATEGORY_GONE, &absent_group, sizeof absent_group},
    {POS_CATEGORY_DROPPED, &absent_group, sizeof absent_group},
    {POS_CHANGE_NAMED, &absent_name, sizeof absent_name},
    {POS_CHANGE_FAILED, &absent_failure, sizeof absent_failure},
    {POS_CHANGE_APPLIED, &absent_change, sizeof absent_change},
    {POS_CHANGE_APPLIED, &absent_change_key, sizeof absent_change_key},
    {POS_CATEGORY_FAILED, &absent_failure, sizeof absent_failure},
    {POS_CATEGORY_APPLIED, &absent_category, sizeof absent_category},
};

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, items_bench_open());
    fill_everything(items_bench_image());
    CHECK(test, items_bench_preset_image());
    memcpy(&before, items_bench_menu(), sizeof before);
    for (uint32_t index = 0; index < sizeof absent_records / sizeof absent_records[0]; index++) {
        const stored_record *record = &absent_records[index];
        CHECK(test, items_bench_fold(record->kind, record->payload, record->bytes));
    }
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof before, &before, sizeof before);
}

static void t_an_item_set_with_values_out_of_range_counts_unapplied(ctest_t *test) {
    pos_item_set set = {.key = 1, .pos_id = 40, .n_groups = POS_ITEM_GROUPS + 1u, .groups = {1, 2, 3, 4}};
    CHECK(test, items_bench_open());
    memcpy(&before, items_bench_menu(), sizeof before);
    CHECK(test, items_bench_fold(POS_ITEM_SET, &set, sizeof set));
    set.n_groups = 1;
    set.status = POS_STATUS_DELETED + 1u;
    CHECK(test, items_bench_fold(POS_ITEM_SET, &set, sizeof set));
    set.status = 0;
    set.forbid = 2;
    CHECK(test, items_bench_fold(POS_ITEM_SET, &set, sizeof set));
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, 3);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, 0);
    CHECK_EQ_U64(test, items_bench_menu()->items[0].key, 0);
}

static void t_put_on_a_stored_key_counter_past_the_limit_is_refused_full(ctest_t *test) {
    static pos_put_item put;
    put = bench_item(40, 40, 300, 0);
    CHECK(test, items_bench_open());
    items_bench_image()->next_key = UINT32_MAX;
    items_bench_image()->n_items = UINT32_MAX;
    CHECK(test, items_bench_preset_image());
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_rejected(0).reason, POS_REJECT_ITEMS_FULL);
    items_bench_image()->next_key = UINT32_MAX - 1u;
    CHECK(test, items_bench_preset_image());
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_ITEM_SET);
    CHECK_EQ_U64(test, bench_item_set(0).key, UINT32_MAX - 1u);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, UINT32_MAX);
    CHECK_EQ_U64(test, items_bench_menu()->next_key, UINT32_MAX);
}

static void t_stored_counts_saturate_and_never_wrap(ctest_t *test) {
    pos_rejected rejected = {.command = POS_COMMAND_PUT_ITEM, .reason = POS_REJECT_BAD_COMMAND};
    pos_key dropped = {.key = 1};
    CHECK(test, items_bench_open());
    items_bench_image()->items[0] = (items_item){.key = 1, .pos_id = 1, .flags = POS_FLAG_PULLED};
    items_bench_image()->n_rejected = UINT32_MAX;
    items_bench_image()->n_unapplied = UINT32_MAX;
    CHECK(test, items_bench_preset_image());
    CHECK(test, items_bench_fold(POS_REJECTED, &rejected, sizeof rejected));
    CHECK(test, bench_change_named(ABSENT, "Друго"));
    CHECK(test, items_bench_fold(POS_ITEM_DROPPED, &dropped, sizeof dropped));
    CHECK_EQ_U64(test, items_bench_menu()->n_rejected, UINT32_MAX);
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, UINT32_MAX);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, 0);
    CHECK_EQ_U64(test, items_bench_menu()->items[0].key, 0);
}

static void t_a_stored_group_count_past_four_is_read_as_four(ctest_t *test) {
    items_view view;
    uint32_t keys[2];
    items_query query = {.group = 9};
    CHECK(test, items_bench_open());
    items_bench_image()->items[0] = (items_item){.key = 1, .pos_id = 1, .groups = {5, 6, 7, 8}, .n_groups = 255,
                                           .flags = POS_FLAG_PULLED};
    items_bench_image()->reserved = 9;
    CHECK(test, items_bench_preset_image());
    CHECK(test, items_item_view(items_bench_menu(), 1, &view));
    CHECK_EQ_U64(test, view.n_groups, POS_ITEM_GROUPS);
    CHECK_EQ_U64(test, items_list(items_bench_menu(), &query, keys, 2), 0);
    query.group = 8;
    CHECK_EQ_U64(test, items_list(items_bench_menu(), &query, keys, 2), 1);
}

static void t_the_gone_run_ends_at_the_highest_stored_pos_id(ctest_t *test) {
    static pos_put_item put;
    CHECK(test, items_bench_open());
    for (uint32_t slot = 0; slot < 8; slot++) {
        items_bench_image()->items[slot] = (items_item){.key = slot + 1u, .pos_id = UINT32_MAX - slot,
                                                  .flags = POS_FLAG_PULLED};
    }
    CHECK(test, items_bench_preset_image());
    CHECK_EQ_I64(test, bench_pull_complete(UINT32_MAX - 2u, 1), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_key_of(0), 2);
    CHECK_EQ_U64(test, bench_key_of(1), 1);
    put = bench_item(UINT32_MAX, 0, 300, 0);
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), ITEMS_GONE_PER_PUT + 1u);
    CHECK_EQ_U64(test, bench_key_of(0), 8);
    CHECK_EQ_U64(test, items_bench_kind(ITEMS_GONE_PER_PUT), POS_ITEM_SET);
}

CTEST_SUITE("items_stored",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"an_item_set_with_values_out_of_range_counts_unapplied", t_an_item_set_with_values_out_of_range_counts_unapplied},
    {"put_on_a_stored_key_counter_past_the_limit_is_refused_full",
     t_put_on_a_stored_key_counter_past_the_limit_is_refused_full},
    {"stored_counts_saturate_and_never_wrap", t_stored_counts_saturate_and_never_wrap},
    {"a_stored_group_count_past_four_is_read_as_four", t_a_stored_group_count_past_four_is_read_as_four},
    {"the_gone_run_ends_at_the_highest_stored_pos_id", t_the_gone_run_ends_at_the_highest_stored_pos_id})
