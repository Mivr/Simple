#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"

static uint8_t add_reason(const char *name, uint8_t mask, uint16_t order) {
    pos_request_category_add add = bench_category_add_request(name, mask, order);
    if (bench_step(POS_REQUEST_CATEGORY_ADD, &add, sizeof add) != EVTEST_OK) return 0;
    if (bench_facts() != 1 || bench_kind(0) != POS_REJECTED) return 0;
    return bench_reason(0);
}

static uint8_t change_reason(const pos_request_category_change *request) {
    if (bench_category_change(request) != 1 || bench_kind(0) != POS_REJECTED) return 0;
    return bench_reason(0);
}

static void t_add_checks_command_name_and_order_in_that_order(ctest_t *test) {
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, add_reason("Ядки", 0, 0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, add_reason("Ядки", POS_CATEGORY_FIELD_ORDER, 0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, add_reason("Ядки", POS_CATEGORY_FIELD_NAME | 4, 0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, add_reason("Ядки", POS_CATEGORY_FIELD_NAME, 5), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, add_reason(" Ядки", POS_CATEGORY_FIELDS_ALL, 10000), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, add_reason("", POS_CATEGORY_FIELD_NAME, 0), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, add_reason("Ядки\t", POS_CATEGORY_FIELD_NAME, 0), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, add_reason("Ядки", POS_CATEGORY_FIELDS_ALL, 10000), POS_REJECT_BAD_ORDER);
    CHECK_EQ_U64(test, add_reason("Коктейли", POS_CATEGORY_FIELDS_ALL, 10000), POS_REJECT_BAD_ORDER);
    CHECK_EQ_U64(test, bench_category_add_ordered("Ядки", POS_CATEGORY_ORDER_MAX), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(test, bench_menu()->n_rejected, 9);
}

static void t_add_with_a_reserved_byte_is_bad_command(ctest_t *test) {
    pos_request_category_add add = bench_category_add_request("Ядки", POS_CATEGORY_FIELD_NAME, 0);
    add.reserved[1] = 1;
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_raw(POS_REQUEST_CATEGORY_ADD, &add, sizeof add), 2);
    CHECK_EQ_U64(test, bench_raw_rejected(0).reason, POS_REJECT_BAD_COMMAND);
}

static void t_add_refuses_a_name_another_category_holds(ctest_t *test) {
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, add_reason("коктейли", POS_CATEGORY_FIELD_NAME, 0), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_COCKTAILS);
    CHECK_EQ_U64(test, add_reason("HOT DRINKS", POS_CATEGORY_FIELD_NAME, 0), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 1);
    CHECK_EQ_U64(test, add_reason("ЯДКИ", POS_CATEGORY_FIELD_NAME, 0), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, bench_rejected(0).change, 0);
    CHECK_EQ_U64(test, add_reason("Ядки за бира", POS_CATEGORY_FIELD_NAME, 0), 0);
}

static void t_a_gone_category_does_not_hold_its_name(ctest_t *test) {
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_complete(BENCH_COCKTAILS, 1), 2);
    CHECK_EQ_U64(test, bench_category_add("hot drinks"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_CHANGE_SET);
}

static void t_an_accepted_add_is_a_waiting_local_category(ctest_t *test) {
    pos_category_change_set set;
    items_category_info info;
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_category_add_ordered("Специални", 12), 1);
    set = *bench_category_set_fact(0);
    CHECK_EQ_U64(test, set.change, 1);
    CHECK_EQ_U64(test, set.rev, 1);
    CHECK_EQ_U64(test, set.group, BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, set.order, 12);
    CHECK_EQ_U64(test, set.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, set.mask, POS_CATEGORY_FIELDS_ALL);
    CHECK_EQ_STR(test, set.name, "Специални");
    info = *bench_category(BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, info.key, 1);
    CHECK_EQ_U64(test, info.flags, POS_CATEGORY_FLAG_LOCAL);
    CHECK_EQ_U64(test, info.sync, ITEMS_SYNC_WAITING);
    CHECK(test, info.empty);
    CHECK(test, info.order_known);
    CHECK_EQ_I64(test, info.order, 12);
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 1);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->change, 2);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->group, BENCH_SECOND_LOCAL);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->order, 0);
}

static void t_change_refuses_bad_commands(ctest_t *test) {
    pos_request_category_change request = bench_category_rename(BENCH_COCKTAILS, "Миксове");
    CHECK(test, bench_open_listed());
    request.mask = 0;
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_BAD_COMMAND);
    request.mask = POS_CATEGORY_FIELD_NAME | 4;
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_BAD_COMMAND);
    request.mask = POS_CATEGORY_FIELD_ORDER;
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_BAD_COMMAND);
    request = bench_category_reorder(BENCH_COCKTAILS, 4);
    request.mask = POS_CATEGORY_FIELD_NAME;
    changes_bench_copy(request.name, sizeof request.name, "Миксове");
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_COCKTAILS);
}

static void t_change_with_a_reserved_byte_is_bad_command(ctest_t *test) {
    pos_request_category_change request = bench_category_reorder(BENCH_COCKTAILS, 4);
    request.reserved = 1;
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_raw(POS_REQUEST_CATEGORY_CHANGE, &request, sizeof request), 2);
    CHECK_EQ_U64(test, bench_raw_rejected(0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_raw_rejected(0).other, BENCH_COCKTAILS);
}

static void t_change_refuses_unknown_and_gone_categories_before_bad_values(ctest_t *test) {
    pos_request_category_change request = bench_category_rename(BENCH_SNACKS, " Ядки");
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_UNKNOWN_GROUP);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_SNACKS);
    request.group = 0;
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_UNKNOWN_GROUP);
    (void)bench_complete(BENCH_HOT, 2);
    request.group = BENCH_SOFT;
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_CATEGORY_GONE);
    request.group = BENCH_HOT;
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_BAD_NAME);
    request = bench_category_reorder(BENCH_HOT, 10000);
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_BAD_ORDER);
}

static void list_with_extras(uint32_t group, uint32_t prev_group) {
    pos_put_category put = bench_listing(group, prev_group, 0);
    put.flags = POS_CATEGORY_FLAG_EXTRAS;
    (void)changes_bench_put_category(&put);
}

static void put_cut_name(uint32_t group, const char *name) {
    pos_group put = {.group = group, .flags = POS_FLAG_NAME_CUT};
    changes_bench_copy(put.name, sizeof put.name, name);
    (void)bench_step(POS_PUT_CATEGORY_NAME, &put, sizeof put);
}

static void t_change_refuses_locked_categories_and_cut_names_without_a_rename(ctest_t *test) {
    pos_request_category_change request = bench_category_reorder(BENCH_COCKTAILS, 4);
    CHECK(test, bench_open_listed());
    list_with_extras(BENCH_COCKTAILS, 0);
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_CATEGORY_LOCKED);
    request = bench_category_rename(BENCH_COCKTAILS, "Миксове");
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_CATEGORY_LOCKED);
    put_cut_name(BENCH_HOT, "Hot drinks of every kind");
    request = bench_category_reorder(BENCH_HOT, 4);
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_CATEGORY_NAME_CUT);
    request = bench_category_rename(BENCH_HOT, "Топли");
    CHECK_EQ_U64(test, bench_category_change(&request), 1);
    request = bench_category_reorder(BENCH_HOT, 4);
    CHECK_EQ_U64(test, bench_category_change(&request), 1);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->mask, POS_CATEGORY_FIELDS_ALL);
}

static void t_no_change_compares_with_the_view_and_order_only_when_known(ctest_t *test) {
    pos_request_category_change request = bench_category_rename(BENCH_COCKTAILS, "Коктейли");
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_NO_CHANGE);
    CHECK_EQ_U64(test, bench_rejected(0).change, 0);
    request = bench_category_rename(BENCH_COCKTAILS, "коктейли");
    CHECK_EQ_U64(test, bench_category_change(&request), 1);
    request = bench_category_reorder(BENCH_HOT, 0);
    CHECK_EQ_U64(test, bench_category_change(&request), 1);
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_NO_CHANGE);
    CHECK_EQ_U64(test, bench_rejected(0).change, 2);
    CHECK(test, bench_open_listed());
    request = bench_category_reorder(BENCH_HOT, BENCH_ORDER_HOT);
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_NO_CHANGE);
}

static void t_change_refuses_a_name_another_category_holds(ctest_t *test) {
    pos_request_category_change request = bench_category_rename(BENCH_HOT, "БЕЗАЛКОХОЛНИ");
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_SOFT);
    request = bench_category_rename(BENCH_HOT, "HOT DRINKS");
    CHECK_EQ_U64(test, bench_category_change(&request), 1);
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 1);
    request = bench_category_rename(BENCH_SOFT, "ядки");
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_FIRST_LOCAL);
}

static void t_a_full_change_counter_is_changes_full(ctest_t *test) {
    pos_request_category_change request = bench_category_reorder(BENCH_HOT, 4);
    CHECK(test, bench_open_listed());
    memcpy(changes_bench_image(), bench_menu(), sizeof(items_menu));
    changes_bench_image()->categories.next_change = UINT32_MAX;
    CHECK(test, changes_bench_preset_image());
    CHECK_EQ_U64(test, change_reason(&request), POS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(test, add_reason("Ядки", POS_CATEGORY_FIELD_NAME, 0), POS_REJECT_GROUPS_FULL);
}

static void t_two_requests_merge_into_one_change_with_rev_2(ctest_t *test) {
    pos_request_category_change rename = bench_category_rename(BENCH_HOT, "Топли");
    pos_request_category_change reorder = bench_category_reorder(BENCH_HOT, 4);
    pos_category_change_set set;
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_category_change(&reorder), 1);
    set = *bench_category_set_fact(0);
    CHECK_EQ_U64(test, set.change, 1);
    CHECK_EQ_U64(test, set.rev, 2);
    CHECK_EQ_U64(test, set.kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, set.mask, POS_CATEGORY_FIELDS_ALL);
    CHECK_EQ_U64(test, set.order, 4);
    CHECK_EQ_STR(test, set.name, "Топли");
    CHECK_EQ_U64(test, bench_menu()->categories.n_changes, 1);
}

static void t_a_request_on_a_local_add_merges_into_the_add(ctest_t *test) {
    pos_request_category_change reorder = bench_category_reorder(BENCH_FIRST_LOCAL, 6);
    pos_category_change_set set;
    CHECK(test, bench_open_listed());
    (void)bench_category_add("Ядки");
    CHECK_EQ_U64(test, bench_category_change(&reorder), 1);
    set = *bench_category_set_fact(0);
    CHECK_EQ_U64(test, set.rev, 2);
    CHECK_EQ_U64(test, set.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, set.mask, POS_CATEGORY_FIELDS_ALL);
    CHECK_EQ_STR(test, set.name, "Ядки");
}

static void t_a_failed_change_is_retried_without_the_no_change_check(ctest_t *test) {
    pos_request_category_change rename = bench_category_rename(BENCH_HOT, "Топли");
    CHECK(test, bench_open_listed());
    (void)bench_category_change(&rename);
    CHECK_EQ_U64(test, bench_category_refused(1, 1, "Locked"), 1);
    rename = bench_category_rename(BENCH_HOT, "Hot drinks");
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->rev, 2);
    CHECK_EQ_U64(test, bench_category(BENCH_HOT)->sync, ITEMS_SYNC_WAITING);
}

CTEST_SUITE("changes_category",
            {"add_checks_command_name_and_order_in_that_order", t_add_checks_command_name_and_order_in_that_order},
            {"add_with_a_reserved_byte_is_bad_command", t_add_with_a_reserved_byte_is_bad_command},
            {"add_refuses_a_name_another_category_holds", t_add_refuses_a_name_another_category_holds},
            {"a_gone_category_does_not_hold_its_name", t_a_gone_category_does_not_hold_its_name},
            {"an_accepted_add_is_a_waiting_local_category", t_an_accepted_add_is_a_waiting_local_category},
            {"change_refuses_bad_commands", t_change_refuses_bad_commands},
            {"change_with_a_reserved_byte_is_bad_command", t_change_with_a_reserved_byte_is_bad_command},
            {"change_refuses_unknown_and_gone_categories_before_bad_values",
             t_change_refuses_unknown_and_gone_categories_before_bad_values},
            {"change_refuses_locked_categories_and_cut_names_without_a_rename",
             t_change_refuses_locked_categories_and_cut_names_without_a_rename},
            {"no_change_compares_with_the_view_and_order_only_when_known",
             t_no_change_compares_with_the_view_and_order_only_when_known},
            {"change_refuses_a_name_another_category_holds", t_change_refuses_a_name_another_category_holds},
            {"a_full_change_counter_is_changes_full", t_a_full_change_counter_is_changes_full},
            {"two_requests_merge_into_one_change_with_rev_2", t_two_requests_merge_into_one_change_with_rev_2},
            {"a_request_on_a_local_add_merges_into_the_add", t_a_request_on_a_local_add_merges_into_the_add},
            {"a_failed_change_is_retried_without_the_no_change_check",
             t_a_failed_change_is_retried_without_the_no_change_check})
