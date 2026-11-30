#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/catfx.h"

static pos_slice_t g_catalog;

static void listed_with_add(void) {
    catfx_listed_menu(&g_catalog);
    (void)catfx_add(&g_catalog, "Специални");
}

static unsigned add_product_into(uint32_t group, const char *name) {
    pos_request_add_t add = posfx_add(name, 450, group);
    add.tax_group = POSFX_TAX;
    add.unit = POSFX_UNIT;
    return posfx_request_add(&g_catalog, &add);
}

static uint8_t refusal(unsigned count) {
    return count == 1 && posfx_type(0) == POS_REJECTED ? posfx_reason(0) : 0;
}

static unsigned send_done(uint32_t change, uint32_t rev, uint32_t group, uint32_t reserved) {
    pos_category_done_t done = {change, rev, group, reserved};
    ev_t command = posfx_ev(POS_CATEGORY_DONE, &done, sizeof done);
    return posfx_send(&g_catalog, &command);
}

static void t_done_of_an_add_at_its_rev_puts_the_category_on_the_pos(ctest_t *t) {
    pos_category_applied_t applied;
    listed_with_add();
    CHECK_EQ_U64(t, add_product_into(CATFX_FIRST_LOCAL, "Бадеми"), 2);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 0);
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, CATFX_NEW_ID), 1);
    applied = catfx_applied_fact(0);
    CHECK_EQ_U64(t, applied.group, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, applied.pos_group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, applied.outcome, POS_APPLIED_DONE);
    CHECK_EQ_U64(t, pos_change_get(&g_catalog, 1, &(pos_change_info_t){0}), true);
    CHECK_EQ_U64(t, posfx_change(&g_catalog, 5).group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 1);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, CATFX_NEW_ID), POS_SYNC_NONE);
    CHECK(t, catfx_named(&g_catalog, CATFX_NEW_ID, "Специални"));
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 1), CATFX_NEW_ID);
    CHECK_EQ_U64(t, posfx_view(&g_catalog, 5).groups[0], CATFX_NEW_ID);
}

static void t_done_of_an_add_below_its_rev_keeps_a_waiting_update(ctest_t *t) {
    pos_request_category_change_t reorder = catfx_reorder(CATFX_FIRST_LOCAL, 6);
    listed_with_add();
    (void)catfx_change(&g_catalog, &reorder);
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, CATFX_NEW_ID), 1);
    CHECK_EQ_U64(t, catfx_applied_fact(0).outcome, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(t, catfx_applied_fact(0).rev, 1);
    CHECK_EQ_U64(t, catfx_kind(&g_catalog, CATFX_NEW_ID), POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, catfx_rev(&g_catalog, CATFX_NEW_ID), 2);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, CATFX_NEW_ID), POS_SYNC_WAITING);
    CHECK(t, !catfx_pushable(&g_catalog, 1));
    CHECK_EQ_U64(t, catfx_list_row(&g_catalog, CATFX_NEW_ID, POSFX_SOFT, 0, "Специални"), 2);
    CHECK(t, catfx_pushable(&g_catalog, 1));
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 2, 0), 1);
    CHECK_EQ_U64(t, catfx_applied_fact(0).outcome, POS_APPLIED_DONE);
    CHECK_EQ_I64(t, catfx_order(&g_catalog, CATFX_NEW_ID), 6);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, CATFX_NEW_ID), POS_SYNC_ON_POS);
}

static void t_done_of_an_update_writes_the_requested_values(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "Топли напитки");
    catfx_listed_menu(&g_catalog);
    (void)catfx_change(&g_catalog, &rename);
    CHECK_EQ_U64(t, refusal(catfx_done(&g_catalog, 1, 1, POSFX_HOT)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_rejected(0).other, POSFX_HOT);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, POSFX_HOT);
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, 0), 1);
    CHECK_EQ_U64(t, catfx_applied_fact(0).pos_group, POSFX_HOT);
    CHECK_EQ_U64(t, catfx_applied_fact(0).outcome, POS_APPLIED_DONE);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_HOT), "Топли напитки"));
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_HOT), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 0);
}

static void t_done_refuses_bad_unknown_failed_and_stale_outcomes(ctest_t *t) {
    listed_with_add();
    CHECK_EQ_U64(t, refusal(send_done(0, 1, CATFX_NEW_ID, 0)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, refusal(send_done(1, 0, CATFX_NEW_ID, 0)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, refusal(send_done(1, 1, CATFX_NEW_ID, 3)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, refusal(send_done(4, 1, CATFX_NEW_ID, 0)), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 0);
    CHECK_EQ_U64(t, refusal(send_done(1, 2, CATFX_NEW_ID, 0)), POS_REJECT_STALE);
    CHECK_EQ_U64(t, posfx_rejected(0).other, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, posfx_rejected(0).change, 1);
    CHECK_EQ_U64(t, refusal(send_done(1, 1, 0, 0)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, refusal(send_done(1, 1, CATFX_SECOND_LOCAL, 0)), POS_REJECT_BAD_COMMAND);
    (void)catfx_refused(&g_catalog, 1, 1, "Server error");
    CHECK_EQ_U64(t, refusal(send_done(1, 1, CATFX_NEW_ID, 0)), POS_REJECT_UNKNOWN_CHANGE);
}

static void t_done_of_an_add_with_a_taken_id_fails_the_add(ctest_t *t) {
    listed_with_add();
    CHECK_EQ_U64(t, catfx_done(&g_catalog, 1, 1, POSFX_HOT), 1);
    CHECK(t, catfx_failed_is(0, 1, "the POS gave it a number another category has"));
    CHECK_EQ_U64(t, catfx_failed_fact(0).rev, 1);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, CATFX_FIRST_LOCAL), POS_SYNC_FAILED);
    CHECK_EQ_U64(t, catfx_flags(&g_catalog, CATFX_FIRST_LOCAL), POS_CATEGORY_FLAG_LOCAL);
}

static void t_refused_at_the_rev_fails_the_change_and_otherwise_is_refused(ctest_t *t) {
    pos_request_category_change_t reorder = catfx_reorder(CATFX_FIRST_LOCAL, 6);
    listed_with_add();
    CHECK_EQ_U64(t, refusal(catfx_refused(&g_catalog, 0, 1, "x")), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, refusal(catfx_refused(&g_catalog, 1, 0, "x")), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, refusal(catfx_refused(&g_catalog, 9, 1, "x")), POS_REJECT_UNKNOWN_CHANGE);
    (void)catfx_change(&g_catalog, &reorder);
    CHECK_EQ_U64(t, refusal(catfx_refused(&g_catalog, 1, 1, "Old")), POS_REJECT_STALE);
    CHECK_EQ_U64(t, refusal(catfx_refused(&g_catalog, 1, 3, "New")), POS_REJECT_STALE);
    CHECK_EQ_U64(t, catfx_refused(&g_catalog, 1, 2, "Името е заето"), 1);
    CHECK(t, catfx_failed_is(0, 1, "Името е заето"));
    CHECK_EQ_U64(t, catfx_failed_fact(0).rev, 2);
    CHECK(t, posfx_is(catfx_info(&g_catalog, CATFX_FIRST_LOCAL).reason, "Името е заето"));
    CHECK(t, catfx_named(&g_catalog, CATFX_FIRST_LOCAL, "Специални"));
    CHECK_EQ_U64(t, refusal(catfx_refused(&g_catalog, 1, 2, "Again")), POS_REJECT_UNKNOWN_CHANGE);
}

static void t_an_invalid_refusal_reason_is_stored_empty(ctest_t *t) {
    listed_with_add();
    CHECK_EQ_U64(t, catfx_refused(&g_catalog, 1, 1, "\xFF\xFE"), 1);
    CHECK_EQ_U64(t, catfx_failed_fact(0).reason[0], 0);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, CATFX_FIRST_LOCAL), POS_SYNC_FAILED);
    CHECK_EQ_U64(t, catfx_info(&g_catalog, CATFX_FIRST_LOCAL).reason.len, 0);
}

static uint8_t discard_reason(uint32_t group) {
    return refusal(catfx_discard(&g_catalog, group));
}

static void t_discard_needs_a_failed_add_that_no_product_waits_for(ctest_t *t) {
    pos_group_id_t reserved = {CATFX_FIRST_LOCAL, 1};
    ev_t command = posfx_ev(POS_REQUEST_CATEGORY_DISCARD, &reserved, sizeof reserved);
    listed_with_add();
    CHECK_EQ_U64(t, discard_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, refusal(posfx_send(&g_catalog, &command)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, discard_reason(CATFX_SNACKS), POS_REJECT_UNKNOWN_GROUP);
    CHECK_EQ_U64(t, discard_reason(POSFX_HOT), POS_REJECT_NOT_DISCARDABLE);
    CHECK_EQ_U64(t, discard_reason(CATFX_FIRST_LOCAL), POS_REJECT_NOT_DISCARDABLE);
    CHECK_EQ_U64(t, posfx_rejected(0).change, 1);
    (void)add_product_into(CATFX_FIRST_LOCAL, "Фъстъци");
    (void)add_product_into(CATFX_FIRST_LOCAL, "Бадеми");
    (void)catfx_refused(&g_catalog, 1, 1, "Server error");
    CHECK_EQ_U64(t, discard_reason(CATFX_FIRST_LOCAL), POS_REJECT_CATEGORY_IN_USE);
    CHECK_EQ_U64(t, posfx_rejected(0).key, 5);
    CHECK_EQ_U64(t, posfx_rejected(0).other, CATFX_FIRST_LOCAL);
}

static void t_discard_of_a_failed_add_frees_its_slot(ctest_t *t) {
    listed_with_add();
    (void)catfx_refused(&g_catalog, 1, 1, "Server error");
    CHECK_EQ_U64(t, catfx_discard(&g_catalog, CATFX_FIRST_LOCAL), 1);
    CHECK_EQ_U64(t, catfx_group_fact(0, POS_CATEGORY_DROPPED), CATFX_FIRST_LOCAL);
    CHECK(t, !pos_category(&g_catalog, CATFX_FIRST_LOCAL, &(pos_category_info_t){0}));
    CHECK_EQ_U64(t, g_catalog.n_groups, 3);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 0);
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 1), 0);
    CHECK_EQ_U64(t, catfx_add(&g_catalog, "Специални"), 1);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).group, CATFX_SECOND_LOCAL);
    CHECK_EQ_U64(t, catfx_change_set_fact(0).change, 2);
}

static void t_products_may_go_into_a_local_category_but_not_a_gone_one(ctest_t *t) {
    pos_request_change_t regroup = posfx_regroup(1, CATFX_FIRST_LOCAL);
    pos_request_add_t add = posfx_add("Кашу", 500, CATFX_FIRST_LOCAL);
    listed_with_add();
    CHECK_EQ_U64(t, refusal(posfx_request_add(&g_catalog, &add)), POS_REJECT_NO_DEFAULTS);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &regroup), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CHANGE_SET);
    CHECK_EQ_U64(t, posfx_view(&g_catalog, 1).groups[0], CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, catfx_complete(&g_catalog, POSFX_COCKTAILS, 1), 2);
    regroup = posfx_regroup(2, POSFX_SOFT);
    CHECK_EQ_U64(t, refusal(posfx_request(&g_catalog, &regroup)), POS_REJECT_CATEGORY_GONE);
    add = posfx_add("Кашу", 500, POSFX_SOFT);
    CHECK_EQ_U64(t, refusal(posfx_request_add(&g_catalog, &add)), POS_REJECT_CATEGORY_GONE);
    regroup = posfx_regroup(2, CATFX_SNACKS);
    CHECK_EQ_U64(t, refusal(posfx_request(&g_catalog, &regroup)), POS_REJECT_UNKNOWN_GROUP);
}

CTEST_SUITE("catalog_category_outcome",
    {"done_of_an_add_at_its_rev_puts_the_category_on_the_pos",
     t_done_of_an_add_at_its_rev_puts_the_category_on_the_pos},
    {"done_of_an_add_below_its_rev_keeps_a_waiting_update", t_done_of_an_add_below_its_rev_keeps_a_waiting_update},
    {"done_of_an_update_writes_the_requested_values", t_done_of_an_update_writes_the_requested_values},
    {"done_refuses_bad_unknown_failed_and_stale_outcomes", t_done_refuses_bad_unknown_failed_and_stale_outcomes},
    {"done_of_an_add_with_a_taken_id_fails_the_add", t_done_of_an_add_with_a_taken_id_fails_the_add},
    {"refused_at_the_rev_fails_the_change_and_otherwise_is_refused",
     t_refused_at_the_rev_fails_the_change_and_otherwise_is_refused},
    {"an_invalid_refusal_reason_is_stored_empty", t_an_invalid_refusal_reason_is_stored_empty},
    {"discard_needs_a_failed_add_that_no_product_waits_for",
     t_discard_needs_a_failed_add_that_no_product_waits_for},
    {"discard_of_a_failed_add_frees_its_slot", t_discard_of_a_failed_add_frees_its_slot},
    {"products_may_go_into_a_local_category_but_not_a_gone_one",
     t_products_may_go_into_a_local_category_but_not_a_gone_one})
