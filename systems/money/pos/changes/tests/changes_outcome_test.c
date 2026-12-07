#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"

static void listed_with_add(void) {
    (void)bench_open_listed();
    (void)bench_category_add("Специални");
}

static unsigned add_product_into(uint32_t group, const char *name) {
    pos_request_add add = changes_bench_add(name, 450, group);
    add.tax_group = BENCH_TAX;
    add.unit = BENCH_UNIT;
    return bench_request_add(&add);
}

static uint8_t refusal(unsigned count) {
    return count == 1 && bench_kind(0) == POS_REJECTED ? bench_reason(0) : 0;
}

static void t_done_of_an_add_at_its_rev_puts_the_category_on_the_pos(ctest_t *test) {
    pos_category_applied applied;
    listed_with_add();
    CHECK_EQ_U64(test, add_product_into(BENCH_FIRST_LOCAL, "Бадеми"), 2);
    CHECK_EQ_U64(test, bench_category_done(1, 1, BENCH_NEW_ID), 1);
    applied = *bench_category_applied_fact(0);
    CHECK_EQ_U64(test, applied.group, BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, applied.pos_group, BENCH_NEW_ID);
    CHECK_EQ_U64(test, applied.outcome, POS_APPLIED_DONE);
    CHECK_EQ_U64(test, bench_change(5)->group, BENCH_NEW_ID);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->sync, ITEMS_SYNC_NONE);
    CHECK(test, bench_category_named(BENCH_NEW_ID, "Специални"));
    CHECK_EQ_U64(test, items_category_of_key(bench_menu(), 1), BENCH_NEW_ID);
    CHECK_EQ_U64(test, bench_view(5)->groups[0], BENCH_NEW_ID);
}

static void t_done_of_an_add_below_its_rev_keeps_a_waiting_update(ctest_t *test) {
    pos_request_category_change reorder = bench_category_reorder(BENCH_FIRST_LOCAL, 6);
    listed_with_add();
    (void)bench_category_change(&reorder);
    CHECK_EQ_U64(test, bench_category_done(1, 1, BENCH_NEW_ID), 1);
    CHECK_EQ_U64(test, bench_category_applied_fact(0)->outcome, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(test, bench_category_applied_fact(0)->rev, 1);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->rev, 2);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->sync, ITEMS_SYNC_WAITING);
    CHECK_EQ_U64(test, bench_list_row(BENCH_NEW_ID, BENCH_SOFT, 0, "Специални"), 2);
    CHECK_EQ_U64(test, bench_category_done(1, 2, 0), 1);
    CHECK_EQ_U64(test, bench_category_applied_fact(0)->outcome, POS_APPLIED_DONE);
    CHECK_EQ_I64(test, bench_category(BENCH_NEW_ID)->order, 6);
    CHECK_EQ_U64(test, bench_category(BENCH_NEW_ID)->sync, ITEMS_SYNC_ON_POS);
}

static void t_done_of_an_update_writes_the_requested_values(ctest_t *test) {
    pos_request_category_change rename = bench_category_rename(BENCH_HOT, "Топли напитки");
    CHECK(test, bench_open_listed());
    (void)bench_category_change(&rename);
    CHECK_EQ_U64(test, refusal(bench_category_done(1, 1, BENCH_HOT)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_HOT);
    CHECK_EQ_U64(test, bench_rejected(0).pos_id, BENCH_HOT);
    CHECK_EQ_U64(test, bench_category_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_category_applied_fact(0)->pos_group, BENCH_HOT);
    CHECK_EQ_U64(test, bench_category_applied_fact(0)->outcome, POS_APPLIED_DONE);
    CHECK(test, changes_bench_is(items_group_name(bench_menu(), BENCH_HOT), "Топли напитки"));
    CHECK_EQ_U64(test, bench_category(BENCH_HOT)->sync, ITEMS_SYNC_ON_POS);
    CHECK_EQ_U64(test, bench_menu()->categories.n_changes, 0);
}

static void t_done_refuses_bad_unknown_failed_and_stale_outcomes(ctest_t *test) {
    listed_with_add();
    CHECK_EQ_U64(test, refusal(bench_category_done(0, 1, BENCH_NEW_ID)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, refusal(bench_category_done(1, 0, BENCH_NEW_ID)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, refusal(bench_category_done(4, 1, BENCH_NEW_ID)), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(test, bench_rejected(0).other, 0);
    CHECK_EQ_U64(test, refusal(bench_category_done(1, 2, BENCH_NEW_ID)), POS_REJECT_STALE);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, bench_rejected(0).change, 1);
    CHECK_EQ_U64(test, refusal(bench_category_done(1, 1, 0)), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, refusal(bench_category_done(1, 1, BENCH_SECOND_LOCAL)), POS_REJECT_BAD_COMMAND);
    (void)bench_category_refused(1, 1, "Server error");
    CHECK_EQ_U64(test, refusal(bench_category_done(1, 1, BENCH_NEW_ID)), POS_REJECT_UNKNOWN_CHANGE);
}

static void t_done_with_a_reserved_word_is_bad_command(ctest_t *test) {
    pos_category_done done = {.change = 1, .rev = 1, .group = BENCH_NEW_ID, .reserved = 3};
    listed_with_add();
    CHECK_EQ_U64(test, bench_raw(POS_CATEGORY_DONE, &done, sizeof done), 2);
    CHECK_EQ_U64(test, bench_raw_rejected(0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_raw_rejected(0).change, 1);
}

static void t_done_of_an_add_with_a_taken_id_fails_the_add(ctest_t *test) {
    listed_with_add();
    CHECK_EQ_U64(test, bench_category_done(1, 1, BENCH_HOT), 1);
    CHECK(test, bench_failed_is(0, 1, "the POS gave it a number another category has"));
    CHECK_EQ_U64(test, bench_failed_fact(0)->rev, 1);
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->sync, ITEMS_SYNC_FAILED);
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->flags, POS_CATEGORY_FLAG_LOCAL);
}

static void t_refused_at_the_rev_fails_the_change_and_otherwise_is_refused(ctest_t *test) {
    pos_request_category_change reorder = bench_category_reorder(BENCH_FIRST_LOCAL, 6);
    listed_with_add();
    CHECK_EQ_U64(test, refusal(bench_category_refused(0, 1, "x")), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, refusal(bench_category_refused(1, 0, "x")), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, refusal(bench_category_refused(9, 1, "x")), POS_REJECT_UNKNOWN_CHANGE);
    (void)bench_category_change(&reorder);
    CHECK_EQ_U64(test, refusal(bench_category_refused(1, 1, "Old")), POS_REJECT_STALE);
    CHECK_EQ_U64(test, refusal(bench_category_refused(1, 3, "New")), POS_REJECT_STALE);
    CHECK_EQ_U64(test, bench_category_refused(1, 2, "Името е заето"), 1);
    CHECK(test, bench_failed_is(0, 1, "Името е заето"));
    CHECK_EQ_U64(test, bench_failed_fact(0)->rev, 2);
    CHECK(test, changes_bench_is(bench_category(BENCH_FIRST_LOCAL)->reason, "Името е заето"));
    CHECK(test, bench_category_named(BENCH_FIRST_LOCAL, "Специални"));
    CHECK_EQ_U64(test, refusal(bench_category_refused(1, 2, "Again")), POS_REJECT_UNKNOWN_CHANGE);
}

static void t_an_invalid_refusal_reason_is_stored_empty(ctest_t *test) {
    listed_with_add();
    CHECK_EQ_U64(test, bench_category_refused(1, 1, "\xFF\xFE"), 1);
    CHECK_EQ_U64(test, bench_failed_fact(0)->reason[0], 0);
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->sync, ITEMS_SYNC_FAILED);
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->reason.len, 0);
}

static uint8_t discard_reason(uint32_t group) {
    return refusal(bench_category_discard(group));
}

static void t_discard_needs_a_failed_add_that_no_product_waits_for(ctest_t *test) {
    pos_request_category_discard reserved = {.call = changes_bench_call(POS_TOOL_REMOVE_CATEGORY), .group = BENCH_FIRST_LOCAL, .reserved = 1};
    listed_with_add();
    CHECK_EQ_U64(test, discard_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_raw(POS_REQUEST_CATEGORY_DISCARD, &reserved, sizeof reserved), 2);
    CHECK_EQ_U64(test, bench_raw_rejected(0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, discard_reason(BENCH_SNACKS), POS_REJECT_UNKNOWN_GROUP);
    CHECK_EQ_U64(test, discard_reason(BENCH_HOT), POS_REJECT_NOT_DISCARDABLE);
    CHECK_EQ_U64(test, discard_reason(BENCH_FIRST_LOCAL), POS_REJECT_NOT_DISCARDABLE);
    CHECK_EQ_U64(test, bench_rejected(0).change, 1);
    (void)add_product_into(BENCH_FIRST_LOCAL, "Фъстъци");
    (void)add_product_into(BENCH_FIRST_LOCAL, "Бадеми");
    (void)bench_category_refused(1, 1, "Server error");
    CHECK_EQ_U64(test, discard_reason(BENCH_FIRST_LOCAL), POS_REJECT_CATEGORY_IN_USE);
    CHECK_EQ_U64(test, bench_rejected(0).key, 5);
    CHECK_EQ_U64(test, bench_rejected(0).other, BENCH_FIRST_LOCAL);
}

static void t_discard_of_a_failed_add_frees_its_slot(ctest_t *test) {
    listed_with_add();
    (void)bench_category_refused(1, 1, "Server error");
    CHECK_EQ_U64(test, bench_category_discard(BENCH_FIRST_LOCAL), 1);
    CHECK_EQ_U64(test, bench_group_of(0), BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_DROPPED);
    CHECK_EQ_U64(test, bench_category(BENCH_FIRST_LOCAL)->group, UINT32_MAX);
    CHECK_EQ_U64(test, bench_menu()->n_groups, 3);
    CHECK_EQ_U64(test, bench_menu()->categories.n_changes, 0);
    CHECK_EQ_U64(test, items_category_of_key(bench_menu(), 1), 0);
    CHECK_EQ_U64(test, bench_category_add("Специални"), 1);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->group, BENCH_SECOND_LOCAL);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->change, 2);
}

static void t_products_may_go_into_a_local_category_but_not_a_gone_one(ctest_t *test) {
    pos_request_change regroup = bench_regroup(1, BENCH_FIRST_LOCAL);
    pos_request_add add = changes_bench_add("Кашу", 500, BENCH_FIRST_LOCAL);
    listed_with_add();
    CHECK_EQ_U64(test, refusal(bench_request_add(&add)), POS_REJECT_NO_DEFAULTS);
    CHECK_EQ_U64(test, bench_request(&regroup), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_SET);
    CHECK_EQ_U64(test, bench_view(1)->groups[0], BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, bench_complete(BENCH_COCKTAILS, 1), 2);
    regroup = bench_regroup(2, BENCH_SOFT);
    CHECK_EQ_U64(test, refusal(bench_request(&regroup)), POS_REJECT_CATEGORY_GONE);
    add = changes_bench_add("Кашу", 500, BENCH_SOFT);
    CHECK_EQ_U64(test, refusal(bench_request_add(&add)), POS_REJECT_CATEGORY_GONE);
    regroup = bench_regroup(2, BENCH_SNACKS);
    CHECK_EQ_U64(test, refusal(bench_request(&regroup)), POS_REJECT_UNKNOWN_GROUP);
}

CTEST_SUITE("changes_outcome",
            {"done_of_an_add_at_its_rev_puts_the_category_on_the_pos",
             t_done_of_an_add_at_its_rev_puts_the_category_on_the_pos},
            {"done_of_an_add_below_its_rev_keeps_a_waiting_update", t_done_of_an_add_below_its_rev_keeps_a_waiting_update},
            {"done_of_an_update_writes_the_requested_values", t_done_of_an_update_writes_the_requested_values},
            {"done_refuses_bad_unknown_failed_and_stale_outcomes", t_done_refuses_bad_unknown_failed_and_stale_outcomes},
            {"done_with_a_reserved_word_is_bad_command", t_done_with_a_reserved_word_is_bad_command},
            {"done_of_an_add_with_a_taken_id_fails_the_add", t_done_of_an_add_with_a_taken_id_fails_the_add},
            {"refused_at_the_rev_fails_the_change_and_otherwise_is_refused",
             t_refused_at_the_rev_fails_the_change_and_otherwise_is_refused},
            {"an_invalid_refusal_reason_is_stored_empty", t_an_invalid_refusal_reason_is_stored_empty},
            {"discard_needs_a_failed_add_that_no_product_waits_for",
             t_discard_needs_a_failed_add_that_no_product_waits_for},
            {"discard_of_a_failed_add_frees_its_slot", t_discard_of_a_failed_add_frees_its_slot},
            {"products_may_go_into_a_local_category_but_not_a_gone_one",
             t_products_may_go_into_a_local_category_but_not_a_gone_one})
