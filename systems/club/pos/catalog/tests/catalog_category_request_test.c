#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/catfx.h"

static pos_slice_t g_catalog;

static void listed(void) {
    catfx_listed_menu(&g_catalog);
}

static unsigned send_add(const pos_request_category_add_t *add) {
    ev_t command = posfx_ev(POS_REQUEST_CATEGORY_ADD, add, sizeof *add);
    return posfx_send(&g_catalog, &command);
}

static uint8_t add_reason(const char *name, uint8_t mask, uint16_t order, uint8_t reserved) {
    pos_request_category_add_t add = catfx_add_request(name, mask, order);
    add.reserved = reserved;
    if (send_add(&add) != 1 || posfx_type(0) != POS_REJECTED) return 0;
    return posfx_reason(0);
}

static uint8_t change_reason(const pos_request_category_change_t *request) {
    if (catfx_change(&g_catalog, request) != 1 || posfx_type(0) != POS_REJECTED) return 0;
    return posfx_reason(0);
}

static void t_add_checks_command_name_and_order_in_that_order(ctest_t *t) {
    listed();
    CHECK_EQ_U64(t, add_reason("Ядки", 0, 0, 0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, add_reason("Ядки", POS_CATEGORY_FIELD_ORDER, 0, 0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, add_reason("Ядки", POS_CATEGORY_FIELD_NAME | 4, 0, 0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, add_reason("Ядки", POS_CATEGORY_FIELD_NAME, 5, 0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, add_reason("Ядки", POS_CATEGORY_FIELD_NAME, 0, 1), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, add_reason(" Ядки", POS_CATEGORY_FIELDS_ALL, 10000, 0), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, add_reason("", POS_CATEGORY_FIELD_NAME, 0, 0), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, add_reason("Ядки\t", POS_CATEGORY_FIELD_NAME, 0, 0), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, add_reason("Ядки", POS_CATEGORY_FIELDS_ALL, 10000, 0), POS_REJECT_BAD_ORDER);
    CHECK_EQ_U64(t, add_reason("Коктейли", POS_CATEGORY_FIELDS_ALL, 10000, 0), POS_REJECT_BAD_ORDER);
    CHECK_EQ_U64(t, catfx_add_ordered(&g_catalog, "Ядки", POS_CATEGORY_ORDER_MAX), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(t, g_catalog.n_rejected, 10);
}

static void t_add_refuses_a_name_another_category_holds(ctest_t *t) {
    listed();
    CHECK_EQ_U64(t, add_reason("коктейли", POS_CATEGORY_FIELD_NAME, 0, 0), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, POSFX_COCKTAILS);
    CHECK_EQ_U64(t, add_reason("HOT DRINKS", POS_CATEGORY_FIELD_NAME, 0, 0), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Ядки"), 1);
    CHECK_EQ_U64(t, add_reason("ЯДКИ", POS_CATEGORY_FIELD_NAME, 0, 0), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, posfx_rejected(0).change, 0);
    CHECK_EQ_U64(t, add_reason("Ядки за бира", POS_CATEGORY_FIELD_NAME, 0, 0), 0);
}

static void t_a_gone_category_does_not_hold_its_name(ctest_t *t) {
    listed();
    CHECK_EQ_U64(t, catfx_complete(&g_catalog, POSFX_COCKTAILS, 1), 2);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "hot drinks"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_CHANGE_SET);
}

static void t_an_accepted_add_is_a_waiting_local_category(ctest_t *t) {
    pos_category_change_set_t set;
    pos_category_info_t info;
    listed();
    CHECK_EQ_U64(t, catfx_add_ordered(&g_catalog, "Специални", 12), 1);
    set = catfx_change_set_fact(0);
    CHECK_EQ_U64(t, set.change, 1);
    CHECK_EQ_U64(t, set.rev, 1);
    CHECK_EQ_U64(t, set.group, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, set.order, 12);
    CHECK_EQ_U64(t, set.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, set.mask, POS_CATEGORY_FIELDS_ALL);
    CHECK_EQ_STR(t, set.name, "Специални");
    CHECK_EQ_U64(t, posfx_fact(0)->h.corr, 77);
    CHECK_EQ_U64(t, posfx_fact(0)->h.mono_ms, 9000);
    info = catfx_info(&g_catalog, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, info.key, 1);
    CHECK_EQ_U64(t, info.flags, POS_CATEGORY_FLAG_LOCAL);
    CHECK_EQ_U64(t, info.sync, POS_SYNC_WAITING);
    CHECK(t, info.empty);
    CHECK(t, info.order_known);
    CHECK_EQ_I64(t, info.order, 12);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Ядки"), 1);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).change, 2);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).group, CATFX_SECOND_LOCAL);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).order, 0);
}

static void t_change_refuses_bad_commands(ctest_t *t) {
    pos_request_category_change_t request = catfx_rename(POSFX_COCKTAILS, "Миксове");
    listed();
    request.mask = 0;
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_BAD_COMMAND);
    request.mask = POS_CATEGORY_FIELD_NAME | 4;
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_BAD_COMMAND);
    request.mask = POS_CATEGORY_FIELD_ORDER;
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_BAD_COMMAND);
    request = catfx_reorder(POSFX_COCKTAILS, 4);
    request.mask = POS_CATEGORY_FIELD_NAME;
    posfx_copy(request.name, sizeof request.name, "Миксове");
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_BAD_COMMAND);
    request = catfx_reorder(POSFX_COCKTAILS, 4);
    request.reserved = 1;
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_rejected(0).other, POSFX_COCKTAILS);
}

static void t_change_refuses_unknown_and_gone_categories_before_bad_values(ctest_t *t) {
    pos_request_category_change_t request = catfx_rename(CATFX_SNACKS, " Ядки");
    listed();
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_UNKNOWN_GROUP);
    CHECK_EQ_U64(t, posfx_rejected(0).other, CATFX_SNACKS);
    request.group = 0;
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_UNKNOWN_GROUP);
    (void)catfx_complete(&g_catalog, POSFX_HOT, 2);
    request.group = POSFX_SOFT;
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_CATEGORY_GONE);
    request.group = POSFX_HOT;
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_BAD_NAME);
    request = catfx_reorder(POSFX_HOT, 10000);
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_BAD_ORDER);
}

static void list_with_extras(uint32_t group, uint32_t prev_group) {
    pos_put_category_t put = catfx_listing(group, prev_group, 0);
    put.flags = POS_CATEGORY_FLAG_EXTRAS;
    (void)catfx_put_category(&g_catalog, &put);
}

static void put_cut_name(uint32_t group, const char *name) {
    pos_group_t put;
    ev_t command;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.flags = POS_FLAG_NAME_CUT;
    posfx_copy(put.name, sizeof put.name, name);
    command = posfx_ev(POS_PUT_CATEGORY_NAME, &put, sizeof put);
    (void)posfx_send(&g_catalog, &command);
}

static void t_change_refuses_locked_categories_and_cut_names_without_a_rename(ctest_t *t) {
    pos_request_category_change_t request = catfx_reorder(POSFX_COCKTAILS, 4);
    listed();
    list_with_extras(POSFX_COCKTAILS, 0);
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_CATEGORY_LOCKED);
    request = catfx_rename(POSFX_COCKTAILS, "Миксове");
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_CATEGORY_LOCKED);
    put_cut_name(POSFX_HOT, "Hot drinks of every kind");
    request = catfx_reorder(POSFX_HOT, 4);
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_CATEGORY_NAME_CUT);
    request = catfx_rename(POSFX_HOT, "Топли");
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &request), 1);
    request = catfx_reorder(POSFX_HOT, 4);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &request), 1);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).mask, POS_CATEGORY_FIELDS_ALL);
}

static void t_no_change_compares_with_the_view_and_order_only_when_known(ctest_t *t) {
    pos_request_category_change_t request = catfx_rename(POSFX_COCKTAILS, "Коктейли");
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_menu(&g_catalog);
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_NO_CHANGE);
    CHECK_EQ_U64(t, posfx_rejected(0).change, 0);
    request = catfx_rename(POSFX_COCKTAILS, "коктейли");
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &request), 1);
    request = catfx_reorder(POSFX_HOT, 0);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &request), 1);
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_NO_CHANGE);
    CHECK_EQ_U64(t, posfx_rejected(0).change, 2);
    listed();
    request = catfx_reorder(POSFX_HOT, CATFX_ORDER_HOT);
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_NO_CHANGE);
}

static void t_change_refuses_a_name_another_category_holds(ctest_t *t) {
    pos_request_category_change_t request = catfx_rename(POSFX_HOT, "БЕЗАЛКОХОЛНИ");
    listed();
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, POSFX_SOFT);
    request = catfx_rename(POSFX_HOT, "HOT DRINKS");
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &request), 1);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Ядки"), 1);
    request = catfx_rename(POSFX_SOFT, "ядки");
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, CATFX_FIRST_LOCAL);
}

static void t_a_full_change_counter_is_changes_full(ctest_t *t) {
    pos_request_category_change_t request = catfx_reorder(POSFX_HOT, 4);
    listed();
    g_catalog.categories.next_change = UINT32_MAX;
    CHECK_EQ_U64(t, change_reason(&request), POS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(t, add_reason("Ядки", POS_CATEGORY_FIELD_NAME, 0, 0), POS_REJECT_GROUPS_FULL);
}

static void t_two_requests_merge_into_one_change_with_rev_2(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "Топли");
    pos_request_category_change_t reorder = catfx_reorder(POSFX_HOT, 4);
    pos_category_change_set_t set;
    listed();
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &reorder), 1);
    set = catfx_change_set_fact(0);
    CHECK_EQ_U64(t, set.change, 1);
    CHECK_EQ_U64(t, set.rev, 2);
    CHECK_EQ_U64(t, set.kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, set.mask, POS_CATEGORY_FIELDS_ALL);
    CHECK_EQ_U64(t, set.order, 4);
    CHECK_EQ_STR(t, set.name, "Топли");
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 1);
}

static void t_a_request_on_a_local_add_merges_into_the_add(ctest_t *t) {
    pos_request_category_change_t reorder = catfx_reorder(CATFX_FIRST_LOCAL, 6);
    pos_category_change_set_t set;
    listed();
    (void)catfx_add(&g_catalog, "Ядки");
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &reorder), 1);
    set = catfx_change_set_fact(0);
    CHECK_EQ_U64(t, set.rev, 2);
    CHECK_EQ_U64(t, set.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, set.mask, POS_CATEGORY_FIELDS_ALL);
    CHECK_EQ_STR(t, set.name, "Ядки");
    CHECK_EQ_U64(t, catfx_push(&g_catalog, 1).send_order, true);
}

static void t_a_failed_change_is_retried_without_the_no_change_check(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "Топли");
    listed();
    (void)catfx_change(&g_catalog, &rename);
    CHECK_EQ_U64(t, catfx_refused(&g_catalog, 1, 1, "Locked"), 1);
    rename = catfx_rename(POSFX_HOT, "Hot drinks");
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).rev, 2);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_HOT), POS_SYNC_WAITING);
}

CTEST_SUITE("catalog_category_request",
    {"add_checks_command_name_and_order_in_that_order", t_add_checks_command_name_and_order_in_that_order},
    {"add_refuses_a_name_another_category_holds", t_add_refuses_a_name_another_category_holds},
    {"a_gone_category_does_not_hold_its_name", t_a_gone_category_does_not_hold_its_name},
    {"an_accepted_add_is_a_waiting_local_category", t_an_accepted_add_is_a_waiting_local_category},
    {"change_refuses_bad_commands", t_change_refuses_bad_commands},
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
