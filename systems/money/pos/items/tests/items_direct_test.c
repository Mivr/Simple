#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"
#include "systems/money/pos/items/tests/items_direct.h"

static items_menu menu;
static items_menu before;
static direct_sink sink;

static void start(void) {
    pos_item_set set = {.key = 1, .pos_id = BENCH_GIN, .price_cents = 650, .tax_group = BENCH_TAX, .unit = BENCH_UNIT,
                        .groups = {BENCH_HOT}, .n_groups = 1};
    pos_group group = {.group = BENCH_HOT};
    memset(&menu, 0, sizeof menu);
    bench_copy(group.name, sizeof group.name, "Hot drinks");
    bench_copy(set.inv, sizeof set.inv, "BAR-17");
    items_direct_fold(&menu, POS_GROUP_SET, &group, sizeof group);
    items_direct_fold(&menu, POS_ITEM_SET, &set, sizeof set);
}

static void run(uint16_t kind, const void *payload, uint32_t bytes, const items_menu *view) {
    direct_call call = {.kind = kind, .payload = payload, .payload_bytes = bytes, .menu = view};
    items_direct_run(&call, &sink);
}

static void check_refused(ctest_t *test, uint16_t command, uint32_t other) {
    CHECK_EQ_U64(test, sink.commits, 1);
    CHECK_EQ_U64(test, items_direct_rejected(&sink, 0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, items_direct_rejected(&sink, 0).command, command);
    CHECK_EQ_U64(test, items_direct_rejected(&sink, 0).other, other);
}

static void t_a_put_item_with_a_reserved_word_set_is_bad_command(ctest_t *test) {
    pos_put_item put = bench_item(BENCH_GIN, 0, 650, BENCH_HOT);
    start();
    run(POS_PUT_ITEM, &put, sizeof put, &menu);
    CHECK_EQ_U64(test, sink.commits, 0);
    put.reserved = 1;
    run(POS_PUT_ITEM, &put, sizeof put, &menu);
    check_refused(test, POS_COMMAND_PUT_ITEM, 0);
    CHECK_EQ_U64(test, items_direct_rejected(&sink, 0).key, 1);
    CHECK_EQ_U64(test, items_direct_rejected(&sink, 0).pos_id, BENCH_GIN);
}

static void t_a_put_name_with_a_reserved_byte_set_is_bad_command(ctest_t *test) {
    pos_put_name put = {.pos_id = BENCH_GIN};
    bench_copy(put.name, sizeof put.name, "Gin tonic");
    start();
    run(POS_PUT_ITEM_NAME, &put, sizeof put, &menu);
    CHECK_EQ_U64(test, sink.commits, 1);
    CHECK_EQ_U64(test, sink.kinds[0], POS_ITEM_NAMED);
    put.reserved[1] = 1;
    run(POS_PUT_ITEM_NAME, &put, sizeof put, &menu);
    check_refused(test, POS_COMMAND_PUT_ITEM_NAME, 0);
    CHECK_EQ_U64(test, items_direct_rejected(&sink, 0).pos_id, BENCH_GIN);
}

static void t_a_put_group_with_a_reserved_byte_set_is_bad_command(ctest_t *test) {
    pos_group put = {.group = BENCH_SOFT};
    bench_copy(put.name, sizeof put.name, "Безалкохолни");
    start();
    run(POS_PUT_GROUP, &put, sizeof put, &menu);
    CHECK_EQ_U64(test, sink.commits, 1);
    CHECK_EQ_U64(test, sink.kinds[0], POS_GROUP_SET);
    put.reserved[0] = 1;
    run(POS_PUT_GROUP, &put, sizeof put, &menu);
    check_refused(test, POS_COMMAND_PUT_GROUP, BENCH_SOFT);
}

static bool short_put_is_refused(const pos_put_item *put) {
    evtest_event event = {.kind = POS_PUT_ITEM, .len = sizeof *put - 4u, .payload = put};
    if (!items_bench_open_menu()) return false;
    memcpy(&before, items_bench_menu(), sizeof before);
    bool refused = evtest_kit_step(items_bench_kit(), &event) != EVTEST_OK;
    return refused && memcmp(&before, items_bench_menu(), sizeof before) == 0;
}

static void t_null_arguments_facts_and_wrong_versions_yield_nothing(ctest_t *test) {
    pos_put_item put = bench_item(BENCH_LEMONADE, 0, 400, BENCH_HOT);
    pos_pull_complete done = {.last_pos_id = 0, .count = 1};
    pos_key gone = {.key = 1};
    start();
    run(POS_PUT_ITEM, &put, sizeof put, NULL);
    CHECK_EQ_U64(test, sink.reserves + sink.commits, 0);
    run(POS_PULL_COMPLETE, &done, sizeof done, NULL);
    CHECK_EQ_U64(test, sink.reserves + sink.commits, 0);
    run(POS_ITEM_GONE, &gone, sizeof gone, &menu);
    CHECK_EQ_U64(test, sink.reserves + sink.commits, 0);
    memcpy(&before, &menu, sizeof before);
    items_direct_fold(&menu, POS_PUT_ITEM, &put, sizeof put);
    items_direct_fold(&menu, POS_PULL_COMPLETE, &done, sizeof done);
    CHECK_EQ_MEM(test, &menu, sizeof menu, &before, sizeof before);
    run(POS_PULL_COMPLETE, &done, sizeof done, &menu);
    CHECK_EQ_U64(test, sink.commits, 1);
    CHECK_EQ_U64(test, sink.kinds[0], POS_ITEM_GONE);
    CHECK(test, short_put_is_refused(&put));
}

CTEST_SUITE("items_direct",
    {"a_put_item_with_a_reserved_word_set_is_bad_command", t_a_put_item_with_a_reserved_word_set_is_bad_command},
    {"a_put_name_with_a_reserved_byte_set_is_bad_command", t_a_put_name_with_a_reserved_byte_set_is_bad_command},
    {"a_put_group_with_a_reserved_byte_set_is_bad_command", t_a_put_group_with_a_reserved_byte_set_is_bad_command},
    {"null_arguments_facts_and_wrong_versions_yield_nothing",
     t_null_arguments_facts_and_wrong_versions_yield_nothing})
