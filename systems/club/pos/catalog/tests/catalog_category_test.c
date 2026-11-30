#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/catfx.h"

static pos_slice_t g_catalog;

static void start(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_log_reset();
    posfx_menu(&g_catalog);
}

static unsigned send_name(const pos_group_t *put) {
    ev_t command = posfx_ev(POS_PUT_CATEGORY_NAME, put, sizeof *put);
    return posfx_send(&g_catalog, &command);
}

static void check_refused(ctest_t *t, unsigned count, uint8_t reason, uint32_t group) {
    CHECK_EQ_U64(t, count, 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_REJECTED);
    CHECK_EQ_U64(t, posfx_reason(0), reason);
    CHECK_EQ_U64(t, posfx_rejected(0).other, group);
}

static void t_category_name_put_rejects_bad_commands_and_names(ctest_t *t) {
    pos_group_t put;
    start();
    check_refused(t, catfx_put_name(&g_catalog, 0, "Нищо"), POS_REJECT_BAD_COMMAND, 0);
    check_refused(t, catfx_put_name(&g_catalog, CATFX_FIRST_LOCAL, "Нищо"), POS_REJECT_BAD_COMMAND, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, posfx_rejected(0).command, POS_PUT_CATEGORY_NAME);
    memset(&put, 0, sizeof put);
    put.group = CATFX_SNACKS;
    put.flags = POS_FLAG_GONE;
    check_refused(t, send_name(&put), POS_REJECT_BAD_COMMAND, CATFX_SNACKS);
    put.flags = 0;
    put.reserved[2] = 1;
    check_refused(t, send_name(&put), POS_REJECT_BAD_COMMAND, CATFX_SNACKS);
    check_refused(t, catfx_put_name(&g_catalog, CATFX_SNACKS, "\xC0\x80"), POS_REJECT_BAD_NAME, CATFX_SNACKS);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, CATFX_SNACKS);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, CATFX_SNACKS, ""), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
}

static void t_category_name_put_sets_new_and_changed_names_only(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, CATFX_SNACKS, "Ядки"), 1);
    CHECK_EQ_U64(t, catfx_group_set_fact(0).group, CATFX_SNACKS);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, CATFX_SNACKS, "Ядки"), 0);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, POSFX_COCKTAILS, "Коктейли"), 0);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, POSFX_COCKTAILS, "Коктейли и шотове"), 1);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_COCKTAILS), "Коктейли и шотове"));
    CHECK_EQ_U64(t, g_catalog.n_groups, 4);
}

static void t_category_name_put_binds_a_waiting_add_case_insensitively(ctest_t *t) {
    pos_category_applied_t applied;
    start();
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Специални"), 1);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, CATFX_NEW_ID, "СПЕЦИАЛНИ"), 2);
    applied = catfx_applied_fact(0);
    CHECK_EQ_U64(t, applied.change, 1);
    CHECK_EQ_U64(t, applied.rev, 1);
    CHECK_EQ_U64(t, applied.group, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, applied.pos_group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, applied.outcome, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(t, catfx_group_set_fact(1).group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 1), CATFX_NEW_ID);
    CHECK_EQ_U64(t, catfx_kind(&g_catalog, CATFX_NEW_ID), POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, CATFX_NEW_ID), POS_SYNC_WAITING);
    CHECK(t, catfx_named(&g_catalog, CATFX_NEW_ID, "Специални"));
    CHECK(t, !pos_category(&g_catalog, CATFX_FIRST_LOCAL, &(pos_category_info_t){0}));
}

static void t_category_name_put_binds_a_failed_add(ctest_t *t) {
    start();
    (void)catfx_add(&g_catalog, "Специални");
    CHECK_EQ_U64(t, catfx_refused(&g_catalog, 1, 1, "Server error"), 1);
    CHECK_EQ_U64(t, catfx_state(&g_catalog, CATFX_FIRST_LOCAL), POS_STATE_FAILED);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, CATFX_NEW_ID, "специални"), 2);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_APPLIED);
    CHECK_EQ_U64(t, catfx_state(&g_catalog, CATFX_NEW_ID), POS_STATE_WAITING);
}

static void t_name_put_skips_bind_for_a_cut_name_known_id_or_other_name(ctest_t *t) {
    pos_group_t put;
    start();
    (void)catfx_add(&g_catalog, "Специални");
    memset(&put, 0, sizeof put);
    put.group = CATFX_NEW_ID;
    put.flags = POS_FLAG_NAME_CUT;
    posfx_copy(put.name, sizeof put.name, "Специални");
    CHECK_EQ_U64(t, send_name(&put), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, POSFX_COCKTAILS, "Специални"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, 41, "Специални вечери"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, CATFX_FIRST_LOCAL), POS_CATEGORY_FLAG_LOCAL);
}

static void fold_local_add(uint32_t change, uint32_t key, const char *name) {
    pos_category_change_set_t set;
    ev_t fact;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = 1;
    set.group = POS_GROUP_LOCAL + key;
    set.kind = POS_CHANGE_ADD;
    set.mask = POS_CATEGORY_FIELD_NAME;
    posfx_copy(set.name, sizeof set.name, name);
    fact = posfx_ev(POS_CATEGORY_CHANGE_SET, &set, sizeof set);
    pos_fold(&g_catalog, &fact);
}

static void t_category_name_put_binds_the_lowest_key_of_equal_names(ctest_t *t) {
    start();
    fold_local_add(1, 3, "Ядки");
    fold_local_add(2, 2, "ЯДКИ");
    CHECK_EQ_U64(t, catfx_put_name(&g_catalog, CATFX_NEW_ID, "ядки"), 2);
    CHECK_EQ_U64(t, catfx_applied_fact(0).change, 2);
    CHECK_EQ_U64(t, catfx_applied_fact(0).group, POS_GROUP_LOCAL + 2u);
}

static void t_item_group_put_binds_and_is_ignored_once_listed(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, POSFX_HOT, "Топли напитки"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_GROUP_SET);
    (void)catfx_list_menu(&g_catalog);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_HOT), "Hot drinks"));
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, POSFX_HOT, "Топли напитки"), 0);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_HOT), "Hot drinks"));
    (void)catfx_add(&g_catalog, "Ядки");
    CHECK_EQ_U64(t, posfx_put_group(&g_catalog, CATFX_SNACKS, "ЯДКИ"), 2);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_APPLIED);
    CHECK_EQ_U64(t, posfx_type(1), POS_GROUP_SET);
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 1), CATFX_SNACKS);
}

static void t_item_and_group_puts_refuse_local_ids(ctest_t *t) {
    pos_put_item_t put = posfx_item(60, 60, 300, CATFX_FIRST_LOCAL);
    start();
    check_refused(t, posfx_put_group(&g_catalog, CATFX_FIRST_LOCAL, "Ядки"), POS_REJECT_BAD_COMMAND,
                  CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, 0);
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, 60);
}

static void check_bad_put(ctest_t *t, const pos_put_category_t *put) {
    check_refused(t, catfx_put_category(&g_catalog, put), POS_REJECT_BAD_COMMAND, put->group);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, put->group);
}

static void t_category_put_rejects_bad_commands(ctest_t *t) {
    pos_put_category_t put = catfx_listing(0, 0, 3);
    start();
    check_bad_put(t, &put);
    put.group = CATFX_FIRST_LOCAL;
    check_bad_put(t, &put);
    put = catfx_listing(POSFX_HOT, CATFX_FIRST_LOCAL, 3);
    check_bad_put(t, &put);
    put = catfx_listing(POSFX_HOT, POSFX_COCKTAILS, 3);
    put.stand = CATFX_FIRST_LOCAL;
    check_bad_put(t, &put);
    put.stand = 0;
    put.flags = POS_CATEGORY_FLAG_LISTED;
    check_bad_put(t, &put);
    put.flags = 0;
    put.reserved[1] = 1;
    check_bad_put(t, &put);
    put.reserved[1] = 0;
    posfx_copy(put.stand_name, sizeof put.stand_name, "Бар");
    check_bad_put(t, &put);
    put.stand = CATFX_STAND;
    put.stand_name[5] = 0;
    put.stand_name[6] = 'x';
    check_bad_put(t, &put);
}

static void t_put_of_an_unknown_group_is_refused_after_its_gone_facts(ctest_t *t) {
    pos_put_category_t put = catfx_listing(8, POSFX_COCKTAILS, 3);
    start();
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 2);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_CATEGORY_GONE), POSFX_HOT);
    CHECK_EQ_U64(t, posfx_reason(1), POS_REJECT_UNKNOWN_GROUP);
    CHECK_EQ_U64(t, posfx_rejected(1).other, 8);
    CHECK_EQ_U64(t, posfx_rejected(1).pos_id, 8);
}

static void t_category_put_lists_once_and_then_yields_nothing(ctest_t *t) {
    pos_put_category_t put = catfx_listing(POSFX_COCKTAILS, 0, CATFX_ORDER_COCKTAILS);
    start();
    CHECK_EQ_U64(t, catfx_list_menu(&g_catalog), 3);
    CHECK_EQ_I64(t, catfx_order(&g_catalog, POSFX_SOFT), CATFX_ORDER_SOFT);
    CHECK(t, catfx_order_known(&g_catalog, POSFX_SOFT));
    CHECK_EQ_U64(t, catfx_list_menu(&g_catalog), 0);
    put.order = -2;
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 1);
    CHECK_EQ_I64(t, catfx_set_fact(0).order, -2);
    put.stand = CATFX_STAND;
    put.flags = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT;
    posfx_copy(put.stand_name, sizeof put.stand_name, "Бар 1");
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, catfx_set_fact(0).flags, POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT);
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 0);
    put.stand_name[0] = 'b';
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 1);
}

static void name_groups(uint32_t first, uint32_t last) {
    uint32_t group;
    memset(&g_catalog, 0, sizeof g_catalog);
    for (group = first; group <= last; group++) (void)catfx_put_name(&g_catalog, group, "Група");
}

static void t_a_gap_in_the_list_marks_at_most_six_categories_gone(ctest_t *t) {
    pos_put_category_t put = catfx_listing(10, 1, 0);
    unsigned index;
    name_groups(1, 10);
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 7);
    for (index = 0; index < 6; index++) CHECK_EQ_U64(t, catfx_group_fact(index, POS_CATEGORY_GONE), 2 + index);
    CHECK_EQ_U64(t, posfx_type(6), POS_CATEGORY_SET);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, 7), POS_CATEGORY_FLAG_GONE);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, 8), 0);
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 2);
    CHECK_EQ_U64(t, catfx_group_fact(1, POS_CATEGORY_GONE), 9);
}

static void t_a_previous_id_at_or_above_the_put_marks_nothing(ctest_t *t) {
    pos_put_category_t put = catfx_listing(3, 9, 0);
    name_groups(1, 10);
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_SET);
    put = catfx_listing(4, 4, 0);
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_SET);
}

static void t_complete_marks_at_most_eight_above_the_last_never_a_local(ctest_t *t) {
    unsigned index;
    name_groups(1, 10);
    (void)catfx_add(&g_catalog, "Ядки");
    CHECK_EQ_U64(t, catfx_complete(&g_catalog, 1, 0), 0);
    CHECK_EQ_U64(t, catfx_complete(&g_catalog, 1, 1), 8);
    for (index = 0; index < 8; index++) CHECK_EQ_U64(t, catfx_group_fact(index, POS_CATEGORY_GONE), 2 + index);
    CHECK_EQ_U64(t, catfx_complete(&g_catalog, 1, 1), 1);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_CATEGORY_GONE), 10);
    CHECK_EQ_U64(t, catfx_complete(&g_catalog, 1, 1), 0);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, CATFX_FIRST_LOCAL), POS_CATEGORY_FLAG_LOCAL);
}

static void t_a_gone_category_listed_again_is_back(ctest_t *t) {
    start();
    (void)catfx_list_menu(&g_catalog);
    CHECK_EQ_U64(t, catfx_complete(&g_catalog, POSFX_COCKTAILS, 1), 2);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_SOFT), POS_SYNC_NONE);
    CHECK_EQ_U64(t, catfx_list_menu(&g_catalog), 2);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, POSFX_SOFT), POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_SOFT), POS_SYNC_ON_POS);
}

static void t_a_waiting_update_fails_when_the_list_shows_extras(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_COCKTAILS, "Миксове");
    pos_put_category_t put = catfx_listing(POSFX_COCKTAILS, 0, CATFX_ORDER_COCKTAILS);
    start();
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    put.flags = POS_CATEGORY_FLAG_EXTRAS;
    CHECK_EQ_U64(t, catfx_put_category(&g_catalog, &put), 2);
    CHECK_EQ_U64(t, posfx_type(0), POS_CATEGORY_SET);
    CHECK_EQ_U64(t, catfx_failed_fact(1).change, 1);
    CHECK_EQ_STR(t, catfx_failed_fact(1).reason, "it now has POS settings a change from here would erase");
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_COCKTAILS), POS_SYNC_FAILED);
    CHECK(t, catfx_named(&g_catalog, POSFX_COCKTAILS, "Коктейли"));
}

static unsigned put_cut_name(uint32_t group, const char *name) {
    pos_group_t put;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.flags = POS_FLAG_NAME_CUT;
    posfx_copy(put.name, sizeof put.name, name);
    return send_name(&put);
}

static unsigned relist(uint32_t group, uint32_t prev_group, int32_t order) {
    pos_put_category_t put = catfx_listing(group, prev_group, order);
    return catfx_put_category(&g_catalog, &put);
}

static void t_a_waiting_update_fails_on_a_cut_name_without_a_rename(ctest_t *t) {
    pos_request_category_change_t reorder = catfx_reorder(POSFX_HOT, 8);
    pos_request_category_change_t rename = catfx_rename(POSFX_SOFT, "Сокове");
    catfx_listed_menu(&g_catalog);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &reorder), 1);
    CHECK_EQ_U64(t, catfx_change(&g_catalog, &rename), 1);
    CHECK_EQ_U64(t, put_cut_name(POSFX_HOT, "Hot drinks and teas"), 1);
    CHECK_EQ_U64(t, relist(POSFX_HOT, POSFX_COCKTAILS, CATFX_ORDER_HOT), 1);
    CHECK(t, catfx_failed_is(0, 1, "its POS name is too long to send back; give a new name too"));
    CHECK_EQ_U64(t, put_cut_name(POSFX_SOFT, "Безалкохолни"), 1);
    CHECK_EQ_U64(t, relist(POSFX_SOFT, POSFX_HOT, CATFX_ORDER_SOFT), 0);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_SOFT), POS_SYNC_WAITING);
}

CTEST_SUITE("catalog_category",
    {"category_name_put_rejects_bad_commands_and_names", t_category_name_put_rejects_bad_commands_and_names},
    {"category_name_put_sets_new_and_changed_names_only", t_category_name_put_sets_new_and_changed_names_only},
    {"category_name_put_binds_a_waiting_add_case_insensitively",
     t_category_name_put_binds_a_waiting_add_case_insensitively},
    {"category_name_put_binds_a_failed_add", t_category_name_put_binds_a_failed_add},
    {"name_put_skips_bind_for_a_cut_name_known_id_or_other_name",
     t_name_put_skips_bind_for_a_cut_name_known_id_or_other_name},
    {"category_name_put_binds_the_lowest_key_of_equal_names", t_category_name_put_binds_the_lowest_key_of_equal_names},
    {"item_group_put_binds_and_is_ignored_once_listed", t_item_group_put_binds_and_is_ignored_once_listed},
    {"item_and_group_puts_refuse_local_ids", t_item_and_group_puts_refuse_local_ids},
    {"category_put_rejects_bad_commands", t_category_put_rejects_bad_commands},
    {"put_of_an_unknown_group_is_refused_after_its_gone_facts",
     t_put_of_an_unknown_group_is_refused_after_its_gone_facts},
    {"category_put_lists_once_and_then_yields_nothing", t_category_put_lists_once_and_then_yields_nothing},
    {"a_gap_in_the_list_marks_at_most_six_categories_gone", t_a_gap_in_the_list_marks_at_most_six_categories_gone},
    {"a_previous_id_at_or_above_the_put_marks_nothing", t_a_previous_id_at_or_above_the_put_marks_nothing},
    {"complete_marks_at_most_eight_above_the_last_never_a_local",
     t_complete_marks_at_most_eight_above_the_last_never_a_local},
    {"a_gone_category_listed_again_is_back", t_a_gone_category_listed_again_is_back},
    {"a_waiting_update_fails_when_the_list_shows_extras", t_a_waiting_update_fails_when_the_list_shows_extras},
    {"a_waiting_update_fails_on_a_cut_name_without_a_rename", t_a_waiting_update_fails_on_a_cut_name_without_a_rename})
