#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/synchub.h"

enum { NOON = 1767268800, ASKED = NOON + 100 };

static void check_invariants(ctest_t *t) {
    CHECK_EQ_U64(t, shub_stats.icash_facts, 0);
    CHECK(t, shub_stats.max_tick_events <= ICASH_MAX_EMIT);
    CHECK(t, shub_stats.max_input_events <= ICASH_MAX_EMIT);
    CHECK_EQ_U64(t, shub_stats.failed_runs, 0);
    CHECK(t, shub_one_call_per_second());
}

static bool warm(void) {
    if (!shub_open()) return false;
    shub_item(5001, 450, "Invented Lager");
    shub_item(5002, 300, "Invented Water");
    (void)shub_ticks(NOON, ASKED, 1);
    return pos_menu_read(shub_catalog()) && shub_pos.n_calls == 6;
}

static const shub_call_t *nth_call_from(int64_t from_utc, size_t nth) {
    size_t index;
    for (index = 0; index < shub_pos.n_calls; index++) {
        if (shub_pos.calls[index].login || shub_pos.calls[index].at_utc < from_utc) continue;
        if (nth-- == 0) return &shub_pos.calls[index];
    }
    return NULL;
}

static uint16_t op_of(int64_t from_utc, size_t nth) {
    const shub_call_t *call = nth_call_from(from_utc, nth);
    return call == NULL ? ICASH_OP_NONE : call->op;
}

static uint32_t waiting_changes(void) {
    uint32_t waiting = 0, failed = 0;
    pos_change_counts(shub_catalog(), &waiting, &failed);
    return waiting + failed * 1000u;
}

static size_t items_named_club(void) {
    size_t index, count = 0;
    for (index = 0; index < shub_pos.n_items; index++) {
        if (memcmp(shub_pos.items[index].inv, "CLUB-", 5) == 0) count++;
    }
    return count;
}

static void t_a_new_item_is_pushed_at_once_and_pulled_right_after(ctest_t *t) {
    pos_view_t view;
    uint32_t key;
    CHECK(t, warm());
    CHECK(t, shub_request_add(650, "Invented Cola"));
    CHECK_EQ_U64(t, waiting_changes(), 1);
    CHECK(t, shub_tick(ASKED));
    CHECK_EQ_U64(t, op_of(ASKED, 0), ICASH_OP_ADD);
    CHECK_EQ_I64(t, nth_call_from(ASKED, 0)->at_utc, ASKED);
    CHECK(t, shub_tick(ASKED + 1));
    CHECK_EQ_U64(t, op_of(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, nth_call_from(ASKED, 1)->arg.offset, 0);
    CHECK(t, shub_tick(ASKED + 2));
    CHECK_EQ_U64(t, waiting_changes(), 0);
    key = pos_key_of_pos_id(shub_catalog(), SHUB_FIRST_POS_ID + 2u);
    CHECK(t, key != 0);
    CHECK(t, pos_view(shub_catalog(), key, &view));
    CHECK_EQ_U64(t, view.sync, POS_SYNC_ON_POS);
    CHECK_EQ_I64(t, view.price_cents, 650);
    (void)shub_ticks(ASKED + 3, ASKED + 5, 1);
    CHECK_EQ_U64(t, shub_sync()->waiting, 0);
    check_invariants(t);
}

static void t_a_price_change_is_pushed_as_an_update_then_pulled(ctest_t *t) {
    uint32_t key;
    CHECK(t, warm());
    key = pos_key_of_pos_id(shub_catalog(), 5001);
    CHECK(t, shub_request_price(key, 500));
    CHECK(t, shub_tick(ASKED));
    CHECK_EQ_U64(t, op_of(ASKED, 0), ICASH_OP_UPDATE);
    CHECK(t, shub_tick(ASKED + 1));
    CHECK_EQ_U64(t, op_of(ASKED, 1), ICASH_OP_GROUPS);
    CHECK(t, shub_tick(ASKED + 2));
    CHECK_EQ_I64(t, shub_pos.items[0].price_cents, 500);
    CHECK_EQ_U64(t, waiting_changes(), 0);
    check_invariants(t);
}

static void fail_next_add(uint8_t outcome, bool lands) {
    shub_pos.fail_op = ICASH_OP_ADD;
    shub_pos.fail_outcome = outcome;
    shub_pos.fail_times = 1;
    shub_pos.fail_lands = lands;
}

static void t_an_add_that_timed_out_but_landed_is_bound_by_the_pull_first(ctest_t *t) {
    CHECK(t, warm());
    CHECK(t, shub_request_add(650, "Invented Cola"));
    fail_next_add(CLUB_NET_TIMEOUT, true);
    (void)shub_ticks(ASKED, ASKED + 200, 1);
    CHECK_EQ_U64(t, op_of(ASKED, 0), ICASH_OP_ADD);
    CHECK_EQ_U64(t, op_of(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_I64(t, nth_call_from(ASKED, 1)->at_utc, ASKED + ICASH_RETRY_BASE_S);
    CHECK_EQ_U64(t, op_of(ASKED, 2), ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, op_of(ASKED, 3), ICASH_OP_UPDATE);
    CHECK_EQ_U64(t, shub_calls_between(ICASH_OP_ADD, ASKED, ASKED + 200), 1);
    CHECK_EQ_U64(t, items_named_club(), 1);
    CHECK_EQ_U64(t, waiting_changes(), 0);
    check_invariants(t);
}

static void t_an_add_that_timed_out_and_did_not_land_is_sent_after_the_pull(ctest_t *t) {
    CHECK(t, warm());
    CHECK(t, shub_request_add(650, "Invented Cola"));
    fail_next_add(CLUB_NET_UNREACHABLE, false);
    (void)shub_ticks(ASKED, ASKED + 200, 1);
    CHECK_EQ_U64(t, op_of(ASKED, 0), ICASH_OP_ADD);
    CHECK_EQ_U64(t, op_of(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, op_of(ASKED, 2), ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, op_of(ASKED, 3), ICASH_OP_ADD);
    CHECK_EQ_U64(t, op_of(ASKED, 4), ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, items_named_club(), 1);
    CHECK_EQ_U64(t, waiting_changes(), 0);
    check_invariants(t);
}

static void t_a_push_that_keeps_failing_is_retried_with_a_growing_delay(ctest_t *t) {
    const int64_t waits[] = {60, 120, 240, 480, 900, 900};
    size_t index;
    CHECK(t, warm());
    CHECK(t, shub_request_add(650, "Invented Cola"));
    fail_next_add(CLUB_NET_UNAUTHORIZED, false);
    shub_pos.fail_times = 7;
    (void)shub_ticks(ASKED, ASKED + 3600, 1);
    for (index = 0; index < 6; index++) {
        const shub_call_t *before = nth_call_from(ASKED, index), *after = nth_call_from(ASKED, index + 1u);
        CHECK(t, before != NULL && after != NULL);
        if (before == NULL || after == NULL) return;
        CHECK_EQ_U64(t, before->op, ICASH_OP_ADD);
        CHECK_EQ_I64(t, after->at_utc - before->at_utc, waits[index]);
    }
    check_invariants(t);
}

static void t_a_refused_push_fails_the_change_without_a_back_off(ctest_t *t) {
    club_sync_status_t status;
    CHECK(t, warm());
    CHECK(t, shub_request_add(650, "Invented Cola"));
    fail_next_add(CLUB_NET_REFUSED, false);
    (void)shub_ticks(ASKED, ASKED + 300, 1);
    CHECK_EQ_U64(t, op_of(ASKED, 0), ICASH_OP_ADD);
    CHECK_EQ_U64(t, op_of(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_I64(t, nth_call_from(ASKED, 1)->at_utc, ASKED + 1);
    CHECK_EQ_U64(t, shub_calls_between(ICASH_OP_ADD, ASKED, ASKED + 300), 1);
    CHECK_EQ_U64(t, waiting_changes(), 1000);
    CHECK(t, icash_status(shub_sync(), &status));
    CHECK_EQ_U64(t, status.failed_changes, 1);
    CHECK_EQ_U64(t, status.waiting_changes, 0);
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_REFUSED);
    check_invariants(t);
}

static void seed_catalog(void) {
    pos_group_t group;
    pos_put_item_t item;
    memset(&group, 0, sizeof group);
    memset(&item, 0, sizeof item);
    group.group = SHUB_GROUP;
    memcpy(group.name, "Drinks", 6);
    item.pos_id = 5001;
    item.price_cents = 450;
    item.tax_group = SHUB_TAX_GROUP;
    item.unit = SHUB_UNIT;
    item.groups[0] = SHUB_GROUP;
    item.n_groups = 1;
    memcpy(item.inv, "INV-0001", 8);
    (void)shub_command(POS_PUT_GROUP, &group, sizeof group);
    (void)shub_command(POS_PUT_ITEM, &item, sizeof item);
}

static void t_a_cold_start_pulls_before_it_pushes_a_waiting_add(ctest_t *t) {
    CHECK(t, shub_open());
    shub_item(5001, 450, "Invented Lager");
    seed_catalog();
    CHECK(t, shub_request_add(650, "Invented Cola"));
    CHECK_EQ_U64(t, waiting_changes(), 1);
    (void)shub_ticks(NOON, NOON + 6, 1);
    CHECK(t, shub_pos.calls[0].login);
    CHECK_EQ_U64(t, shub_pos.calls[0].op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, shub_pos.calls[1].op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, shub_pos.calls[2].op, ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, shub_pos.calls[3].op, ICASH_OP_ADD);
    CHECK_EQ_U64(t, shub_pos.calls[4].op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, shub_pos.calls[5].op, ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, waiting_changes(), 0);
    check_invariants(t);
}

CTEST_SUITE("icashsync_push",
            {"a_new_item_is_pushed_at_once_and_pulled_right_after", t_a_new_item_is_pushed_at_once_and_pulled_right_after},
            {"a_price_change_is_pushed_as_an_update_then_pulled", t_a_price_change_is_pushed_as_an_update_then_pulled},
            {"an_add_that_timed_out_but_landed_is_bound_by_the_pull_first",
             t_an_add_that_timed_out_but_landed_is_bound_by_the_pull_first},
            {"an_add_that_timed_out_and_did_not_land_is_sent_after_pull",
             t_an_add_that_timed_out_and_did_not_land_is_sent_after_the_pull},
            {"a_push_that_keeps_failing_is_retried_with_a_growing_delay",
             t_a_push_that_keeps_failing_is_retried_with_a_growing_delay},
            {"a_refused_push_fails_the_change_without_a_back_off", t_a_refused_push_fails_the_change_without_a_back_off},
            {"a_cold_start_pulls_before_it_pushes_a_waiting_add", t_a_cold_start_pulls_before_it_pushes_a_waiting_add})
