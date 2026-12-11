#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

static evhost_config config;

static void earlier_orders(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(5, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(7, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_back_state()->orders, 2);
    evhost_close(&kit_host);
}

static void later_order(ctest_t *test, const ev_application *application) {
    config = kit_config(application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(11, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_back_state()->orders, 3);
    CHECK(test, kit_states_match());
}

static void t_link_route_added_later_starts_at_the_end(ctest_t *test) {
    earlier_orders(test);
    later_order(test, &trio_late_application);
    CHECK_EQ_U64(test, pair_audit_state()->orders, 1);
    CHECK_EQ_U64(test, pair_audit_state()->order_sum, 11);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), AUDIT, AUDIT_ORDER), 1);
}

static void t_link_backfill_into_a_new_system_takes_every_earlier_record(ctest_t *test) {
    earlier_orders(test);
    later_order(test, &trio_backfill_application);
    CHECK_EQ_U64(test, pair_audit_state()->orders, 3);
    CHECK_EQ_U64(test, pair_audit_state()->order_sum, 5 + 7 + 11);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), AUDIT, AUDIT_ORDER), 3);
}

static void t_link_routed_record_is_taken_once_across_reopens(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(9, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, BACK), 1);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, BACK), 1);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_back_state()->orders, 1);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), BACK, BACK_ORDER), 1);
    CHECK_EQ_U64(test, pair_front_state()->dones, 1);
    CHECK(test, kit_states_match());
}

static void t_link_reply_comes_back_through_both_routes(ctest_t *test) {
    uint32_t count;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(21, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    count = kit_walk();
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, BACK_ORDER), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, WORK_DONE), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, FRONT_DONE), 1);
    CHECK_EQ_U64(test, pair_front_state()->done_sum, 21);
}

static uint64_t done_after_one_run(bool links_in_group) {
    kit_reset();
    config = kit_config(&pair_application);
    config.links_in_group = links_in_group;
    if (kit_open(&config, NULL) != EVHOST_OK || kit_ask(21, ACT_ORDER) != EVHOST_OK) return UINT64_MAX;
    if (evhost_run(&kit_host, NULL) != EVHOST_OK) return UINT64_MAX;
    return pair_front_state()->done_sum;
}

static void t_link_reply_comes_back_in_the_same_group_with_links_in_group(ctest_t *test) {
    CHECK_EQ_U64(test, done_after_one_run(false), 0);
    CHECK_EQ_U64(test, done_after_one_run(true), 21);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, FRONT_DONE), 1);
    CHECK(test, kit_states_match());
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_back_state()->orders, 1);
    CHECK_EQ_U64(test, pair_front_state()->done_sum, 21);
}

CTEST_SUITE("evhost_link", {"link_route_added_later_starts_at_the_end", t_link_route_added_later_starts_at_the_end},
            {"link_backfill_into_a_new_system_takes_every_earlier_record",
             t_link_backfill_into_a_new_system_takes_every_earlier_record},
            {"link_routed_record_is_taken_once_across_reopens", t_link_routed_record_is_taken_once_across_reopens},
            {"link_reply_comes_back_through_both_routes", t_link_reply_comes_back_through_both_routes},
            {"link_reply_comes_back_in_the_same_group_with_links_in_group",
             t_link_reply_comes_back_in_the_same_group_with_links_in_group})
