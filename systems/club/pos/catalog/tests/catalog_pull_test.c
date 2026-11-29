#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/posfx.h"

static pos_slice_t g_catalog, g_before;

static void reset_menu(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_menu(&g_catalog);
}

static pos_item_set_t item_set_fact(unsigned index) {
    pos_item_set_t set;
    memset(&set, 0xFF, sizeof set);
    (void)ev_get(posfx_fact(index), pos_type(POS_ITEM_SET), &set, sizeof set);
    return set;
}

static pos_key_t key_fact(unsigned index, uint16_t type) {
    pos_key_t fact = {0, 0};
    (void)ev_get(posfx_fact(index), pos_type(type), &fact, sizeof fact);
    return fact;
}

static void check_bad_put(ctest_t *t, const pos_put_item_t *put) {
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, put), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_rejected(0).command, POS_PUT_ITEM);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, put->pos_id);
}

static void t_put_item_with_bad_ids_counts_or_flags_is_bad_command(ctest_t *t) {
    pos_put_item_t put;
    reset_menu();
    put = posfx_item(0, 0, 100, POSFX_HOT);
    check_bad_put(t, &put);
    put = posfx_item(60, 0, 100, POSFX_HOT);
    put.n_groups = 5;
    check_bad_put(t, &put);
    put = posfx_item(60, 0, 100, 0);
    put.n_groups = 1;
    check_bad_put(t, &put);
    put = posfx_item(60, 0, 100, POSFX_HOT);
    put.groups[1] = POSFX_SOFT;
    check_bad_put(t, &put);
    put = posfx_item(60, 0, 100, POSFX_HOT);
    put.status = 2;
    check_bad_put(t, &put);
    put = posfx_item(60, 0, 100, POSFX_HOT);
    put.forbid = 2;
    check_bad_put(t, &put);
    put = posfx_item(60, 0, 100, POSFX_HOT);
    put.flags = POS_FLAG_NAME_CUT;
    check_bad_put(t, &put);
    put = posfx_item(60, 0, 100, POSFX_HOT);
    put.reserved = 1;
    check_bad_put(t, &put);
}

static void t_put_item_with_an_invalid_inventory_number_is_bad_command(ctest_t *t) {
    pos_put_item_t put = posfx_item(POSFX_GIN, 0, 650, POSFX_COCKTAILS);
    reset_menu();
    put.inv[2] = (char)0xC0;
    check_bad_put(t, &put);
    CHECK_EQ_U64(t, posfx_rejected(0).key, posfx_key(&g_catalog, POSFX_GIN));
    put = posfx_item(POSFX_GIN, 0, 650, POSFX_COCKTAILS);
    put.inv[19] = 'X';
    put.inv[10] = 0;
    check_bad_put(t, &put);
}

static void t_bad_put_emits_no_gone_facts(ctest_t *t) {
    pos_put_item_t put = posfx_item(POSFX_MOJITO, 0, 750, POSFX_COCKTAILS);
    reset_menu();
    put.status = 7;
    check_bad_put(t, &put);
    CHECK_EQ_U64(t, g_catalog.items[0].flags & POS_FLAG_GONE, 0);
}

static void t_new_put_sets_an_item_with_the_next_key_and_copies_corr(ctest_t *t) {
    pos_put_item_t put = posfx_item(50, POSFX_MOJITO, 300, POSFX_SOFT);
    pos_item_set_t set;
    reset_menu();
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    set = item_set_fact(0);
    CHECK_EQ_U64(t, posfx_type(0), POS_ITEM_SET);
    CHECK_EQ_U64(t, set.key, 5);
    CHECK_EQ_U64(t, set.pos_id, 50);
    CHECK_EQ_U64(t, set.flags, 0);
    CHECK_EQ_STR(t, set.inv, "BAR-50");
    CHECK_EQ_U64(t, posfx_fact(0)->h.corr, 77);
    CHECK_EQ_U64(t, posfx_fact(0)->h.mono_ms, 9000);
    CHECK_EQ_U64(t, posfx_key(&g_catalog, 50), 5);
    CHECK_EQ_U64(t, g_catalog.next_key, 6);
}

static void t_identical_put_yields_nothing(ctest_t *t) {
    pos_put_item_t put = posfx_item(POSFX_ESPRESSO, POSFX_GIN, 200, POSFX_HOT);
    reset_menu();
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 0);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, POSFX_ESPRESSO, "Espresso"), 0);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, POSFX_HOT, "Hot drinks"), 0);
}

static void t_changed_put_is_an_outside_edit(ctest_t *t) {
    pos_put_item_t put = posfx_item(POSFX_ESPRESSO, POSFX_GIN, 220, POSFX_HOT);
    reset_menu();
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).key, 2);
    CHECK_EQ_U64(t, item_set_fact(0).flags, POS_FLAG_OUTSIDE);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 2), POS_LAST_OUTSIDE);
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 2), 220);
}

static void t_outside_is_clear_for_fields_a_waiting_change_covers(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 250);
    pos_put_item_t put = posfx_item(POSFX_ESPRESSO, POSFX_GIN, 220, POSFX_HOT);
    reset_menu();
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).flags, 0);
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 2), 250);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 2), POS_LAST_NONE);
    put.forbid = 1;
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).flags, POS_FLAG_OUTSIDE);
}

static void t_tax_unit_status_and_inventory_are_never_covered(ctest_t *t) {
    pos_request_change_t all = posfx_reprice(2, 250);
    pos_put_item_t put = posfx_item(POSFX_ESPRESSO, POSFX_GIN, 200, POSFX_HOT);
    reset_menu();
    all.mask = POS_FIELD_PRICE | POS_FIELD_SALES;
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &all), 1);
    put.unit = 3;
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).flags, POS_FLAG_OUTSIDE);
    put = posfx_item(POSFX_ESPRESSO, POSFX_GIN, 200, POSFX_HOT);
    put.inv[0] = 'C';
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).flags, POS_FLAG_OUTSIDE);
}

static void t_a_failed_change_does_not_cover(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 250);
    pos_put_item_t put = posfx_item(POSFX_ESPRESSO, POSFX_GIN, 220, POSFX_HOT);
    reset_menu();
    (void)posfx_request(&g_catalog, &reprice);
    (void)posfx_refused(&g_catalog, 1, 1, "Item is locked");
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).flags, POS_FLAG_OUTSIDE);
}

static uint32_t local_add(const char *name) {
    pos_request_add_t add = posfx_add(name, 450, POSFX_SOFT);
    (void)posfx_request_add(&g_catalog, &add);
    return 5;
}

static void check_bind(ctest_t *t, const char *inv, uint32_t pos_id) {
    pos_put_item_t put = posfx_item(pos_id, POSFX_MOJITO, 450, POSFX_SOFT);
    pos_change_applied_t applied;
    posfx_copy(put.inv, sizeof put.inv, inv);
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 2);
    CHECK_EQ_U64(t, item_set_fact(0).key, 5);
    CHECK_EQ_U64(t, item_set_fact(0).flags, 0);
    CHECK(t, ev_get(posfx_fact(1), pos_type(POS_CHANGE_APPLIED), &applied, sizeof applied));
    CHECK_EQ_U64(t, applied.change, 1);
    CHECK_EQ_U64(t, applied.rev, 1);
    CHECK_EQ_U64(t, applied.key, 5);
    CHECK_EQ_U64(t, applied.pos_id, pos_id);
    CHECK_EQ_U64(t, applied.outcome, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(t, posfx_change_kind(&g_catalog, 5), POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, posfx_change_pos_id(&g_catalog, 5), pos_id);
}

static void t_put_binds_a_local_add_by_its_inventory_number(ctest_t *t) {
    reset_menu();
    CHECK_EQ_U64(t, local_add("Айрян"), 5);
    check_bind(t, "CLUB-5", 60);
    CHECK_EQ_U64(t, posfx_key(&g_catalog, 60), 5);
    CHECK_EQ_U64(t, posfx_flags(&g_catalog, 5) & POS_FLAG_LOCAL, 0);
}

static void t_bind_compares_ascii_letters_case_insensitively(ctest_t *t) {
    reset_menu();
    (void)local_add("Айрян");
    check_bind(t, "club-5", 61);
}

static void t_bind_revives_a_failed_add(ctest_t *t) {
    reset_menu();
    (void)local_add("Айрян");
    (void)posfx_refused(&g_catalog, 1, 1, "Timeout");
    check_bind(t, "CLUB-5", 62);
    CHECK_EQ_U64(t, posfx_change_state(&g_catalog, 5), POS_STATE_WAITING);
}

static void t_a_cut_inventory_number_never_binds(ctest_t *t) {
    pos_put_item_t put = posfx_item(63, POSFX_MOJITO, 450, POSFX_SOFT);
    reset_menu();
    (void)local_add("Айрян");
    posfx_copy(put.inv, sizeof put.inv, "CLUB-5");
    put.flags = POS_FLAG_INV_CUT;
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).key, 6);
    CHECK_EQ_U64(t, posfx_flags(&g_catalog, 5) & POS_FLAG_LOCAL, POS_FLAG_LOCAL);
}

static void t_put_of_an_applied_but_never_pulled_item_sets_it_without_outside(ctest_t *t) {
    pos_put_item_t put = posfx_item(64, POSFX_MOJITO, 999, POSFX_SOFT);
    reset_menu();
    (void)local_add("Айрян");
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 64), 1);
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).flags, 0);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 5), POS_LAST_APPLIED);
}

static void t_name_put_rejects_bad_commands_names_and_unknown_items(ctest_t *t) {
    pos_put_name_t put;
    ev_t command;
    reset_menu();
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, 0, "Espresso"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    memset(&put, 0, sizeof put);
    put.pos_id = POSFX_ESPRESSO;
    put.flags = POS_FLAG_INV_CUT;
    command = posfx_ev(POS_PUT_ITEM_NAME, &put, sizeof put);
    CHECK_EQ_U64(t, posfx_send(&g_catalog, &command), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_rejected(0).key, 2);
    put.flags = 0;
    put.reserved[1] = 1;
    command = posfx_ev(POS_PUT_ITEM_NAME, &put, sizeof put);
    CHECK_EQ_U64(t, posfx_send(&g_catalog, &command), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, POSFX_ESPRESSO, "Esp\xED\xA0\x80"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, 99, "Espresso"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_UNKNOWN_ITEM);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, 99);
    CHECK_EQ_U64(t, posfx_rejected(0).key, 0);
}

static pos_item_named_t named_fact(void) {
    pos_item_named_t named;
    memset(&named, 0xFF, sizeof named);
    (void)ev_get(posfx_fact(0), pos_type(POS_ITEM_NAMED), &named, sizeof named);
    return named;
}

static void t_first_name_is_not_outside_and_a_rename_is(ctest_t *t) {
    pos_put_item_t put = posfx_item(50, POSFX_MOJITO, 300, POSFX_SOFT);
    reset_menu();
    (void)posfx_put_item(&g_catalog, &put);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, 50, "Боза"), 1);
    CHECK_EQ_U64(t, named_fact().flags, 0);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, 50, ""), 1);
    CHECK_EQ_U64(t, named_fact().flags, POS_FLAG_OUTSIDE);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, 50, "Боза"), 1);
    CHECK_EQ_U64(t, named_fact().flags, 0);
}

static void t_name_put_covered_by_a_waiting_rename_is_not_outside(ctest_t *t) {
    pos_request_change_t rename = posfx_rename(2, "Еспресо");
    pos_put_name_t put;
    ev_t command;
    reset_menu();
    (void)posfx_request(&g_catalog, &rename);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, POSFX_ESPRESSO, "Espresso doppio"), 1);
    CHECK_EQ_U64(t, named_fact().flags, 0);
    CHECK(t, posfx_named(&g_catalog, 2, "Еспресо"));
    memset(&put, 0, sizeof put);
    put.pos_id = POSFX_ESPRESSO;
    put.flags = POS_FLAG_NAME_CUT;
    posfx_copy(put.name, sizeof put.name, "Espresso doppio");
    command = posfx_ev(POS_PUT_ITEM_NAME, &put, sizeof put);
    CHECK_EQ_U64(t, posfx_send(&g_catalog, &command), 1);
    CHECK_EQ_U64(t, named_fact().flags, POS_FLAG_NAME_CUT);
}

static void t_group_put_rejects_bad_commands_and_names_and_sets_changes(ctest_t *t) {
    pos_group_t put;
    ev_t command;
    reset_menu();
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, 0, "Нищо"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    memset(&put, 0, sizeof put);
    put.group = 12;
    put.flags = POS_FLAG_GONE;
    command = posfx_ev(POS_PUT_GROUP, &put, sizeof put);
    CHECK_EQ_U64(t, posfx_send(&g_catalog, &command), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 12);
    put.flags = 0;
    put.reserved[0] = 4;
    command = posfx_ev(POS_PUT_GROUP, &put, sizeof put);
    CHECK_EQ_U64(t, posfx_send(&g_catalog, &command), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, 12, "\xF8\x88\x80\x80"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, POSFX_HOT, "Топли напитки"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_HOT), "Топли напитки"));
}

static void pull_ten(void) {
    uint32_t pos_id;
    memset(&g_catalog, 0, sizeof g_catalog);
    (void)posfx_put_group(&g_catalog, POSFX_SOFT, "Безалкохолни");
    for (pos_id = 10; pos_id <= 100; pos_id += 10) posfx_pull(&g_catalog, pos_id, pos_id - 10u, 100, POSFX_SOFT, "Сок");
    (void)posfx_pull_complete(&g_catalog, 100, 10);
}

static void t_a_gap_marks_the_skipped_items_at_most_six_per_put(ctest_t *t) {
    pos_put_item_t put = posfx_item(90, 0, 100, POSFX_SOFT);
    pull_ten();
    posfx_copy(put.inv, sizeof put.inv, "BAR-90");
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 6);
    CHECK_EQ_U64(t, key_fact(0, POS_ITEM_GONE).key, 1);
    CHECK_EQ_U64(t, key_fact(5, POS_ITEM_GONE).key, 6);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 6), POS_SALE_GONE);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 7), POS_SALE_ON);
    put.prev_pos_id = 50;
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 2);
    CHECK_EQ_U64(t, key_fact(0, POS_ITEM_GONE).key, 7);
    CHECK_EQ_U64(t, key_fact(1, POS_ITEM_GONE).key, 8);
}

static void t_prev_at_or_above_the_put_marks_nothing(ctest_t *t) {
    pos_put_item_t put = posfx_item(50, 50, 100, POSFX_SOFT);
    pull_ten();
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 0);
    put.prev_pos_id = 90;
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 0);
}

static void t_pull_complete_marks_above_the_last_at_most_eight(ctest_t *t) {
    pull_ten();
    CHECK_EQ_U64(t, posfx_pull_complete(&g_catalog, 10, 1), 8);
    CHECK_EQ_U64(t, key_fact(0, POS_ITEM_GONE).key, 2);
    CHECK_EQ_U64(t, key_fact(7, POS_ITEM_GONE).key, 9);
    CHECK_EQ_U64(t, posfx_pull_complete(&g_catalog, 10, 1), 1);
    CHECK_EQ_U64(t, key_fact(0, POS_ITEM_GONE).key, 10);
    CHECK_EQ_U64(t, posfx_pull_complete(&g_catalog, 10, 1), 0);
}

static void t_an_empty_pull_marks_nothing(ctest_t *t) {
    pull_ten();
    CHECK_EQ_U64(t, posfx_pull_complete(&g_catalog, 0, 0), 0);
}

static void t_local_and_never_pulled_items_are_never_marked(ctest_t *t) {
    pos_request_add_t add = posfx_add("Айрян", 300, POSFX_SOFT);
    pull_ten();
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 105), 1);
    add = posfx_add("Кефир", 300, POSFX_SOFT);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, posfx_pull_complete(&g_catalog, 100, 10), 0);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 11), POS_SALE_ON);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 12), POS_SALE_ON);
}

static void t_a_gone_item_put_again_is_back(ctest_t *t) {
    pos_put_item_t put = posfx_item(100, 90, 100, POSFX_SOFT);
    pull_ten();
    (void)posfx_pull_complete(&g_catalog, 90, 9);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 10), POS_SALE_GONE);
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, item_set_fact(0).flags, 0);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 10), POS_SALE_ON);
}

static void t_null_arguments_facts_and_wrong_versions_yield_nothing(ctest_t *t) {
    pos_put_item_t put = posfx_item(70, 0, 100, POSFX_SOFT);
    ev_t command = posfx_ev(POS_PUT_ITEM, &put, sizeof put);
    ev_t fact = posfx_ev(POS_ITEM_SET, &put, sizeof put);
    const void *slices[1] = {&g_catalog};
    rx_emit_t out = {NULL, 0, POS_MAX_EMIT};
    reset_menu();
    g_before = g_catalog;
    CHECK_EQ_U64(t, posfx_react(&g_catalog, &fact), 0);
    command.h.ver = 9;
    CHECK_EQ_U64(t, posfx_react(&g_catalog, &command), 0);
    command.h.ver = 1;
    CHECK_EQ_U64(t, posfx_react(NULL, &command), 0);
    CHECK_EQ_U64(t, posfx_react(&g_catalog, NULL), 0);
    pos_react(NULL, &command, &out);
    pos_react(slices, &command, NULL);
    CHECK_EQ_U64(t, out.n, 0);
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_before, sizeof g_before);
}

CTEST_SUITE("catalog_pull",
    {"put_item_with_bad_ids_counts_or_flags_is_bad_command", t_put_item_with_bad_ids_counts_or_flags_is_bad_command},
    {"put_item_with_an_invalid_inventory_number_is_bad_command",
     t_put_item_with_an_invalid_inventory_number_is_bad_command},
    {"bad_put_emits_no_gone_facts", t_bad_put_emits_no_gone_facts},
    {"new_put_sets_an_item_with_the_next_key_and_copies_corr",
     t_new_put_sets_an_item_with_the_next_key_and_copies_corr},
    {"identical_put_yields_nothing", t_identical_put_yields_nothing},
    {"changed_put_is_an_outside_edit", t_changed_put_is_an_outside_edit},
    {"outside_is_clear_for_fields_a_waiting_change_covers", t_outside_is_clear_for_fields_a_waiting_change_covers},
    {"tax_unit_status_and_inventory_are_never_covered", t_tax_unit_status_and_inventory_are_never_covered},
    {"a_failed_change_does_not_cover", t_a_failed_change_does_not_cover},
    {"put_binds_a_local_add_by_its_inventory_number", t_put_binds_a_local_add_by_its_inventory_number},
    {"bind_compares_ascii_letters_case_insensitively", t_bind_compares_ascii_letters_case_insensitively},
    {"bind_revives_a_failed_add", t_bind_revives_a_failed_add},
    {"a_cut_inventory_number_never_binds", t_a_cut_inventory_number_never_binds},
    {"put_of_an_applied_but_never_pulled_item_sets_it_without_outside",
     t_put_of_an_applied_but_never_pulled_item_sets_it_without_outside},
    {"name_put_rejects_bad_commands_names_and_unknown_items", t_name_put_rejects_bad_commands_names_and_unknown_items},
    {"first_name_is_not_outside_and_a_rename_is", t_first_name_is_not_outside_and_a_rename_is},
    {"name_put_covered_by_a_waiting_rename_is_not_outside", t_name_put_covered_by_a_waiting_rename_is_not_outside},
    {"group_put_rejects_bad_commands_and_names_and_sets_changes",
     t_group_put_rejects_bad_commands_and_names_and_sets_changes},
    {"a_gap_marks_the_skipped_items_at_most_six_per_put", t_a_gap_marks_the_skipped_items_at_most_six_per_put},
    {"prev_at_or_above_the_put_marks_nothing", t_prev_at_or_above_the_put_marks_nothing},
    {"pull_complete_marks_above_the_last_at_most_eight", t_pull_complete_marks_above_the_last_at_most_eight},
    {"an_empty_pull_marks_nothing", t_an_empty_pull_marks_nothing},
    {"local_and_never_pulled_items_are_never_marked", t_local_and_never_pulled_items_are_never_marked},
    {"a_gone_item_put_again_is_back", t_a_gone_item_put_again_is_back},
    {"null_arguments_facts_and_wrong_versions_yield_nothing", t_null_arguments_facts_and_wrong_versions_yield_nothing})
