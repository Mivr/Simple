#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { ROWS = 30, EVENT_TAG = 200, TAG = 3, PARTY = 4 };

static bool cold_start(void) {
    uint8_t tag;
    if (!dfx_open()) return false;
    for (tag = 1; tag <= ROWS; tag++) (void)dfx_row(tag, DFX_NOW - 86400 + (int64_t)tag * 60);
    dfx_event(EVENT_TAG);
    return dfx_tick(DFX_NOW);
}

static bool waiting_change(uint8_t party) {
    return cold_start() && dfx_request_party(TAG, party, DFX_NOW + 1);
}

static uint8_t mirror_party(void) {
    resv_view_t view;
    uint8_t id_bytes[16];
    dfx_id(TAG, id_bytes);
    return resv_view(dfx_resv(), id_bytes, &view) ? view.core.party : 0;
}

static uint32_t change_of(const dfx_call_t *call) {
    d1_arg_change_t arg;
    memcpy(&arg, call->arg, sizeof arg);
    return arg.change;
}

static size_t push_calls_at(int64_t at_utc) {
    return dfx_calls_between(D1_OP_PUSH, at_utc, at_utc + 1);
}

static void t_a_waiting_change_is_checked_then_written_at_once(ctest_t *t) {
    size_t before;
    CHECK(t, waiting_change(PARTY));
    before = dfx_site.n_calls;
    CHECK(t, dfx_tick(DFX_NOW + 1));
    CHECK_EQ_U64(t, dfx_site.n_calls, before + 2);
    CHECK_EQ_U64(t, dfx_call_at(before)->operation, D1_OP_CHECK);
    CHECK_EQ_U64(t, dfx_call_at(before)->verdict, D1_DONE_NOT_APPLIED);
    CHECK_EQ_U64(t, dfx_call_at(before + 1)->operation, D1_OP_PUSH);
    CHECK_EQ_I64(t, dfx_call_at(before + 1)->at_utc, DFX_NOW + 1);
    CHECK_EQ_U64(t, dfx_find(TAG)->core.party, PARTY);
    CHECK_EQ_U64(t, mirror_party(), PARTY);
    CHECK_EQ_U64(t, dfx_sync()->counts.waiting, 1);
    (void)dfx_tick(DFX_NOW + 2);
    CHECK_EQ_U64(t, dfx_sync()->counts.waiting, 0);
    CHECK_EQ_U64(t, dfx_sync()->run.push.change, 0);
    CHECK(t, dfx_quiet());
}

static void t_a_check_that_finds_the_change_applied_writes_nothing(ctest_t *t) {
    CHECK(t, waiting_change(PARTY));
    dfx_find(TAG)->core.party = PARTY;
    CHECK(t, dfx_tick(DFX_NOW + 1));
    CHECK_EQ_U64(t, dfx_calls(D1_OP_CHECK), 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), 0);
    CHECK_EQ_U64(t, mirror_party(), PARTY);
    (void)dfx_ticks(DFX_NOW + 2, DFX_NOW + 200, 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), 0);
    CHECK_EQ_U64(t, dfx_sync()->counts.waiting, 0);
    CHECK(t, dfx_quiet());
}

static void t_a_write_that_times_out_is_retried_with_growing_waits(ctest_t *t) {
    CHECK(t, waiting_change(PARTY));
    dfx_site.fail_op = D1_OP_PUSH;
    dfx_site.fail_outcome = CLUB_NET_TIMEOUT;
    dfx_site.fail_times = 3;
    (void)dfx_ticks(DFX_NOW + 1, DFX_NOW + 1200, 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), 4);
    CHECK_EQ_U64(t, push_calls_at(DFX_NOW + 1), 1);
    CHECK_EQ_U64(t, push_calls_at(DFX_NOW + 61), 1);
    CHECK_EQ_U64(t, push_calls_at(DFX_NOW + 181), 1);
    CHECK_EQ_U64(t, push_calls_at(DFX_NOW + 421), 1);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_CHECK, DFX_NOW + 1, DFX_NOW + 422), 4);
    CHECK_EQ_U64(t, mirror_party(), PARTY);
    CHECK_EQ_U64(t, dfx_sync()->run.streak, 0);
    CHECK(t, dfx_quiet());
}

static void t_the_wait_between_failed_writes_stops_at_fifteen_minutes(ctest_t *t) {
    size_t index;
    int64_t last = 0, longest = 0;
    CHECK(t, waiting_change(PARTY));
    dfx_site.fail_op = D1_OP_PUSH;
    dfx_site.fail_outcome = CLUB_NET_UNREACHABLE;
    dfx_site.fail_times = 9;
    (void)dfx_ticks(DFX_NOW + 1, DFX_NOW + 6 * 3600, 5);
    for (index = 0; index < dfx_site.n_calls; index++) {
        const dfx_call_t *call = dfx_call_at(index);
        if (call->operation != D1_OP_PUSH) continue;
        if (last != 0 && call->at_utc - last > longest) longest = call->at_utc - last;
        last = call->at_utc;
    }
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), 10);
    CHECK(t, longest >= D1_RETRY_MAX_S && longest < D1_RETRY_MAX_S + 5);
    CHECK(t, dfx_quiet());
}

static void t_a_write_that_landed_despite_the_timeout_is_not_sent_again(ctest_t *t) {
    CHECK(t, waiting_change(PARTY));
    dfx_site.fail_op = D1_OP_PUSH;
    dfx_site.fail_outcome = CLUB_NET_TIMEOUT;
    dfx_site.fail_times = 1;
    dfx_site.fail_lands = true;
    (void)dfx_ticks(DFX_NOW + 1, DFX_NOW + 300, 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_CHECK), 2);
    CHECK_EQ_U64(t, dfx_last_call() != NULL, 1);
    CHECK_EQ_U64(t, mirror_party(), PARTY);
    CHECK_EQ_U64(t, dfx_sync()->counts.waiting, 0);
    CHECK(t, dfx_quiet());
}

static void t_an_unsure_write_is_checked_before_a_second_write(ctest_t *t) {
    CHECK(t, waiting_change(PARTY));
    dfx_site.unsure_times = 1;
    (void)dfx_ticks(DFX_NOW + 1, DFX_NOW + 120, 1);
    CHECK_EQ_U64(t, push_calls_at(DFX_NOW + 1), 1);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_CHECK, DFX_NOW + 1, DFX_NOW + 2), 2);
    CHECK_EQ_U64(t, push_calls_at(DFX_NOW + 61), 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), 2);
    CHECK_EQ_U64(t, mirror_party(), PARTY);
    CHECK(t, dfx_quiet());
}

static void t_five_unsure_writes_fail_the_change(ctest_t *t) {
    CHECK(t, waiting_change(PARTY));
    dfx_site.unsure_times = 10;
    (void)dfx_ticks(DFX_NOW + 1, DFX_NOW + 1200, 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), D1_PUSH_ROUNDS_MAX);
    CHECK_EQ_U64(t, push_calls_at(DFX_NOW + 901), 1);
    CHECK_EQ_U64(t, dfx_last_call() != NULL, 1);
    CHECK_EQ_U64(t, dfx_sync()->counts.waiting, 0);
    CHECK_EQ_U64(t, dfx_sync()->counts.failed, 1);
    CHECK(t, dfx_quiet());
}

static void t_two_changes_on_one_reservation_are_written_in_order(ctest_t *t) {
    uint32_t first = 0, second = 0;
    size_t index;
    CHECK(t, waiting_change(3));
    CHECK(t, dfx_request_party(TAG, 5, DFX_NOW + 1));
    CHECK(t, dfx_tick(DFX_NOW + 1));
    for (index = 0; index < dfx_site.n_calls; index++) {
        const dfx_call_t *call = dfx_call_at(index);
        if (call->operation != D1_OP_PUSH) continue;
        if (first == 0) {
            first = change_of(call);
        } else {
            second = change_of(call);
        }
    }
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), 2);
    CHECK(t, first != 0 && second > first);
    CHECK_EQ_U64(t, dfx_find(TAG)->core.party, 5);
    CHECK_EQ_U64(t, mirror_party(), 5);
    CHECK(t, dfx_quiet());
}

static bool zero_bytes(const void *bytes, size_t total) {
    const uint8_t *byte = bytes;
    size_t index;
    for (index = 0; index < total; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

static uint32_t waiting_in_mirror(void) {
    resv_counts_t counts;
    resv_counts(dfx_resv(), &counts);
    return counts.waiting;
}

static void t_a_restart_checks_the_row_before_writing_again(ctest_t *t) {
    d1_arg_changed_t arg;
    size_t before;
    CHECK(t, waiting_change(PARTY));
    dfx_site.fail_op = D1_OP_PUSH;
    dfx_site.fail_outcome = CLUB_NET_TIMEOUT;
    dfx_site.fail_times = 1;
    dfx_site.fail_lands = true;
    CHECK(t, dfx_tick(DFX_NOW + 1));
    CHECK(t, dfx_restart());
    CHECK(t, zero_bytes(dfx_sync(), sizeof(d1sync_slice_t)));
    CHECK_EQ_U64(t, waiting_in_mirror(), 1);
    before = dfx_site.n_calls;
    CHECK(t, dfx_tick(DFX_NOW + 5));
    memcpy(&arg, dfx_call_at(before)->arg, sizeof arg);
    CHECK_EQ_U64(t, dfx_call_at(before)->operation, D1_OP_RESV_CHANGED);
    CHECK_EQ_I64(t, arg.from_ms, 0);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_PUSH), 1);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_CHECK, DFX_NOW + 5, DFX_NOW + 6), 1);
    CHECK_EQ_U64(t, mirror_party(), PARTY);
    CHECK(t, dfx_quiet());
}

CTEST_SUITE("d1sync_push",
            {"a_waiting_change_is_checked_then_written_at_once", t_a_waiting_change_is_checked_then_written_at_once},
            {"a_check_that_finds_the_change_applied_writes_nothing",
             t_a_check_that_finds_the_change_applied_writes_nothing},
            {"a_write_that_times_out_is_retried_with_growing_waits",
             t_a_write_that_times_out_is_retried_with_growing_waits},
            {"the_wait_between_failed_writes_stops_at_fifteen_minutes",
             t_the_wait_between_failed_writes_stops_at_fifteen_minutes},
            {"a_write_that_landed_despite_the_timeout_is_not_sent_again",
             t_a_write_that_landed_despite_the_timeout_is_not_sent_again},
            {"an_unsure_write_is_checked_before_a_second_write", t_an_unsure_write_is_checked_before_a_second_write},
            {"five_unsure_writes_fail_the_change", t_five_unsure_writes_fail_the_change},
            {"two_changes_on_one_reservation_are_written_in_order",
             t_two_changes_on_one_reservation_are_written_in_order},
            {"a_restart_checks_the_row_before_writing_again", t_a_restart_checks_the_row_before_writing_again})
