#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum { COLD_EXCHANGES = 125, AFTER_COLD = IJ_NOW + 300, RETRY_AFTER_S = 30, DETAIL_PAUSE_S = 20 };

static bool cold_start(void) {
    if (!ij_open(IJ_CONFIG_FULL)) return false;
    ij_seed();
    return ij_ticks(IJ_NOW, AFTER_COLD) == COLD_EXCHANGES;
}

static void fault_next(ij_fault_t fault, ij_method_t method, uint16_t retry_after_s) {
    ij_pos.fault = (uint8_t)fault;
    ij_pos.fault_method = (uint8_t)method;
    ij_pos.fault_times = 1;
    ij_pos.retry_after_s = retry_after_s;
}

static void t_a_rate_limit_answer_waits_its_retry_after(ctest_t *t) {
    club_sync_status_t status;
    CHECK(t, cold_start());
    fault_next(IJ_FAULT_LIMITED, IJ_M_ITEMS, RETRY_AFTER_S);
    ij_sync_now();
    CHECK_EQ_U64(t, ij_tick(AFTER_COLD), 1);
    CHECK_EQ_U64(t, ij_tick(AFTER_COLD + 1), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_LIMITED);
    CHECK(t, icash_adapter.status(ij_sync(), &status));
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, ij_ticks(AFTER_COLD + 2, AFTER_COLD + 1 + RETRY_AFTER_S), 0);
    CHECK_EQ_U64(t, ij_ticks(AFTER_COLD + 1 + RETRY_AFTER_S, AFTER_COLD + 1 + RETRY_AFTER_S + 100), 5);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ITEMS], 1 + 2);
    CHECK_EQ_U64(t, ij_pos.exchanges, COLD_EXCHANGES + 2 + 5);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK(t, ij_quiet());
}

static void t_a_rate_limited_receipt_pauses_the_details_only(ctest_t *t) {
    CHECK(t, ij_open(IJ_CONFIG_FULL));
    ij_seed();
    CHECK_EQ_U64(t, ij_ticks(IJ_NOW, IJ_NOW + 10), 10);
    fault_next(IJ_FAULT_LIMITED, IJ_M_RECEIPT, DETAIL_PAUSE_S);
    CHECK_EQ_U64(t, ij_tick(IJ_NOW + 10), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, ij_ticks(IJ_NOW + 11, IJ_NOW + 20), 0);
    CHECK_EQ_U64(t, ij_ticks(IJ_NOW + 20, IJ_NOW + 30), 2);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_DELETED], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_OPEN], 1);
    CHECK_EQ_U64(t, ij_ticks(IJ_NOW + 30, AFTER_COLD), 113);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_RECEIPT], IJ_COMPLETE_RECEIPTS + 1);
    CHECK_EQ_U64(t, ij_pos.exchanges, COLD_EXCHANGES + 1);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    CHECK(t, ij_quiet());
}

static void t_an_expired_session_logs_in_again_and_repeats_the_call(ctest_t *t) {
    CHECK(t, cold_start());
    fault_next(IJ_FAULT_EXPIRE, IJ_M_ITEMS, 0);
    ij_sync_now();
    CHECK_EQ_U64(t, ij_tick(AFTER_COLD), 1);
    CHECK_EQ_U64(t, ij_tick(AFTER_COLD + 1), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, ij_tick(AFTER_COLD + 2), 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_LOGIN], 2);
    CHECK_EQ_U64(t, ij_tick(AFTER_COLD + 3), 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ITEMS], 3);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, ij_ticks(AFTER_COLD + 4, AFTER_COLD + 100), 4);
    CHECK_EQ_U64(t, ij_pos.exchanges, COLD_EXCHANGES + 4 + 4);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    CHECK(t, ij_quiet());
}

static void t_missing_configuration_makes_no_call(ctest_t *t) {
    club_sync_status_t status;
    CHECK(t, ij_open(IJ_CONFIG_NO_KEY));
    ij_seed();
    CHECK_EQ_U64(t, ij_tick(IJ_NOW), 1);
    CHECK_EQ_U64(t, ij_stats.refused_builds, 1);
    CHECK(t, icash_adapter.status(ij_sync(), &status));
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_U64(t, ij_ticks(IJ_NOW + 1, IJ_NOW + ICASH_CONFIG_RETRY_S), 0);
    CHECK_EQ_U64(t, ij_tick(IJ_NOW + ICASH_CONFIG_RETRY_S), 1);
    CHECK_EQ_U64(t, ij_stats.refused_builds, 2);
    ij_sync_now();
    CHECK_EQ_U64(t, ij_tick(IJ_NOW + ICASH_CONFIG_RETRY_S + 1), 1);
    CHECK_EQ_U64(t, ij_stats.builds, 3);
    CHECK_EQ_U64(t, ij_stats.refused_builds, 3);
    CHECK_EQ_U64(t, ij_pos.exchanges, 0);
    CHECK_EQ_U64(t, ij_facts(), 0);
    CHECK(t, ij_quiet());
}

CTEST_SUITE("icjoint_trouble",
            {"a_rate_limit_answer_waits_its_retry_after", t_a_rate_limit_answer_waits_its_retry_after},
            {"a_rate_limited_receipt_pauses_the_details_only", t_a_rate_limited_receipt_pauses_the_details_only},
            {"an_expired_session_logs_in_again_and_repeats_the_call",
             t_an_expired_session_logs_in_again_and_repeats_the_call},
            {"missing_configuration_makes_no_call", t_missing_configuration_makes_no_call})
