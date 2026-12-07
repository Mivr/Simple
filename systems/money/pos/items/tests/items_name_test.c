#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

static void check_refused(ctest_t *test, uint8_t reason) {
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_rejected(0).reason, reason);
    CHECK_EQ_U64(test, items_bench_rejected(0).command, POS_COMMAND_PUT_ITEM_NAME);
}

static void t_name_put_rejects_bad_commands_names_and_unknown_items(ctest_t *test) {
    pos_put_name put = {.pos_id = BENCH_ESPRESSO, .flags = POS_FLAG_INV_CUT};
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, items_bench_put_name(0, "Espresso"), EVTEST_OK);
    check_refused(test, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_I64(test, bench_put_name_raw(&put), EVTEST_OK);
    check_refused(test, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, items_bench_rejected(0).key, 2);
    CHECK_EQ_I64(test, items_bench_put_name(BENCH_ESPRESSO, "Esp\xED\xA0\x80"), EVTEST_OK);
    check_refused(test, POS_REJECT_BAD_NAME);
    CHECK_EQ_I64(test, items_bench_put_name(99, "Espresso"), EVTEST_OK);
    check_refused(test, POS_REJECT_UNKNOWN_ITEM);
    CHECK_EQ_U64(test, items_bench_rejected(0).pos_id, 99);
    CHECK_EQ_U64(test, items_bench_rejected(0).key, 0);
}

static void t_first_name_is_not_outside_and_a_rename_is(ctest_t *test) {
    pos_put_item put = bench_item(50, BENCH_MOJITO, 300, BENCH_SOFT);
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_I64(test, items_bench_put_name(50, "Боза"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_item_named(0).flags, 0);
    CHECK_EQ_I64(test, items_bench_put_name(50, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_item_named(0).flags, POS_FLAG_OUTSIDE);
    CHECK_EQ_I64(test, items_bench_put_name(50, "Боза"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_item_named(0).flags, 0);
}

static void t_name_put_covered_by_a_waiting_rename_is_not_outside(ctest_t *test) {
    pos_put_name put = {.pos_id = BENCH_ESPRESSO, .flags = POS_FLAG_NAME_CUT};
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_change_set(1, 2, POS_CHANGE_UPDATE, POS_FIELD_NAME));
    CHECK(test, bench_change_named(1, "Еспресо"));
    CHECK_EQ_I64(test, items_bench_put_name(BENCH_ESPRESSO, "Espresso doppio"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_item_named(0).flags, 0);
    CHECK(test, items_bench_is(items_bench_view(2).name, "Еспресо"));
    bench_copy(put.name, sizeof put.name, "Espresso doppio");
    CHECK_EQ_I64(test, bench_put_name_raw(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_item_named(0).flags, POS_FLAG_NAME_CUT);
}

static void t_a_name_put_after_an_applied_add_is_outside(ctest_t *test) {
    pos_put_item put = bench_item(60, BENCH_MOJITO, 450, BENCH_SOFT);
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_local_add(1, 5, "Айрян"));
    bench_copy(put.inv, sizeof put.inv, "CLUB-5");
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK(test, bench_change_applied(1, 5, 60, POS_APPLIED_DONE));
    CHECK_EQ_I64(test, items_bench_put_name(60, "Айрян от бара"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_item_named(0).flags, POS_FLAG_OUTSIDE);
    CHECK(test, items_bench_is(items_bench_view(5).name, "Айрян от бара"));
}

CTEST_SUITE("items_name",
    {"name_put_rejects_bad_commands_names_and_unknown_items", t_name_put_rejects_bad_commands_names_and_unknown_items},
    {"first_name_is_not_outside_and_a_rename_is", t_first_name_is_not_outside_and_a_rename_is},
    {"name_put_covered_by_a_waiting_rename_is_not_outside", t_name_put_covered_by_a_waiting_rename_is_not_outside},
    {"a_name_put_after_an_applied_add_is_outside", t_a_name_put_after_an_applied_add_is_outside})
