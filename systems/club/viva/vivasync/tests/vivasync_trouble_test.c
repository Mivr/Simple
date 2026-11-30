#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivasync/tests/vshub.h"

enum { NOON = 1796032800, MINUTE = 60, HOUR = 3600, DAY = 86400, STEP = 60 };

static bool notified_since(uint32_t notification, int64_t since) {
    const notify_record_t *record = notify_get(vshub_notify(), notification);
    uint8_t subject[CLUB_ID_BYTES];
    viva_failing_subject(since, subject);
    return record != NULL && record->kind == NOTIFY_KIND_ADAPTER_FAILING &&
           memcmp(record->subject, subject, CLUB_ID_BYTES) == 0;
}

static void t_a_day_of_failures_raises_once_through_notify(ctest_t *test) {
    const notify_record_t *record;
    CHECK(test, vshub_open());
    vshub_fail(CLUB_NET_UNREACHABLE, 0, 0, VSHUB_FOREVER);
    (void)vshub_ticks(NOON, NOON + DAY - STEP, STEP);
    CHECK_EQ_I64(test, vshub_sync()->failing_since_utc, NOON);
    CHECK_EQ_U64(test, vshub_stats.opened, 0);
    CHECK_EQ_U64(test, notify_count(vshub_notify()), 0);
    (void)vshub_ticks(NOON + DAY - STEP, NOON + DAY + 3 * HOUR, STEP);
    CHECK_EQ_U64(test, vshub_stats.opened, 1);
    CHECK_EQ_U64(test, notify_count(vshub_notify()), 1);
    CHECK(test, notified_since(1, NOON));
    record = notify_get(vshub_notify(), 1);
    CHECK(test, record != NULL && record->raised_utc >= NOON + DAY && record->raised_utc <= NOON + DAY + 15 * MINUTE);
    CHECK_EQ_U64(test, vshub_stats.viva_facts, 0);
    CHECK(test, vshub_replay_rebuilds());
}

static void t_not_configured_raises_nothing(ctest_t *test) {
    CHECK(test, vshub_open());
    vshub_config("VIVA_MERCHANT_ID", NULL);
    (void)vshub_ticks(NOON, NOON + DAY + 2 * HOUR, STEP);
    CHECK(test, vshub_calls(VIVA_OP_NONE) >= 100);
    CHECK_EQ_U64(test, vshub_exchanges(VIVA_OP_NONE), 0);
    CHECK_EQ_I64(test, vshub_sync()->failing_since_utc, 0);
    CHECK_EQ_U64(test, vshub_stats.opened, 0);
}

static void t_account_off_raises_nothing(ctest_t *test) {
    CHECK(test, vshub_open());
    (void)vshub_ticks(NOON, NOON + DAY + 2 * HOUR, STEP);
    CHECK(test, vshub_calls(VIVA_OP_ACCOUNT_TXNS) >= 4);
    CHECK_EQ_U64(test, vshub_exchanges(VIVA_OP_ACCOUNT_TXNS), 0);
    CHECK_EQ_I64(test, vshub_sync()->failing_since_utc, 0);
    CHECK_EQ_I64(test, vshub_sync()->last_failure_utc, 0);
    CHECK_EQ_U64(test, vshub_stats.opened, 0);
}

static void t_a_new_episode_after_a_success_raises_again(ctest_t *test) {
    int64_t again;
    CHECK(test, vshub_open());
    vshub_fail(CLUB_NET_BAD_ANSWER, 500, 0, VSHUB_FOREVER);
    (void)vshub_ticks(NOON, NOON + DAY + HOUR, STEP);
    CHECK_EQ_U64(test, vshub_stats.opened, 1);
    vshub_fail(CLUB_NET_OK, 0, 0, 0);
    (void)vshub_ticks(NOON + DAY + HOUR, NOON + DAY + 2 * HOUR, STEP);
    CHECK_EQ_I64(test, vshub_sync()->failing_since_utc, 0);
    CHECK_EQ_U64(test, vshub_stats.opened, 1);
    vshub_fail(CLUB_NET_BAD_ANSWER, 500, 0, VSHUB_FOREVER);
    (void)vshub_ticks(NOON + DAY + 2 * HOUR, NOON + 2 * DAY + 2 * HOUR, STEP);
    again = vshub_sync()->failing_since_utc;
    CHECK(test, again >= NOON + DAY + 2 * HOUR);
    CHECK_EQ_U64(test, vshub_stats.opened, 1);
    (void)vshub_ticks(NOON + 2 * DAY + 2 * HOUR, NOON + 2 * DAY + 4 * HOUR, STEP);
    CHECK_EQ_U64(test, vshub_stats.opened, 2);
    CHECK_EQ_U64(test, notify_count(vshub_notify()), 2);
    CHECK(test, notified_since(1, NOON));
    CHECK(test, notified_since(2, again));
}

static void t_a_stale_done_gives_nothing(ctest_t *test) {
    club_tick_t tick = {NOON + DAY + 15 * MINUTE, 0};
    club_net_done_t done;
    CHECK(test, vshub_open());
    vshub_fail(CLUB_NET_UNREACHABLE, 0, 0, VSHUB_FOREVER);
    (void)vshub_ticks(NOON, NOON + DAY - MINUTE, STEP);
    CHECK(test, vshub_command(CLUB_TICK, &tick, sizeof tick) == HUB_OK);
    CHECK(test, vshub_sync()->op != VIVA_OP_NONE);
    memset(&done, 0, sizeof done);
    done.call = vshub_sync()->call + 1u;
    done.op = vshub_sync()->op;
    done.adapter = CLUB_ADAPTER_VIVA;
    done.outcome = CLUB_NET_UNREACHABLE;
    done.now_utc = NOON + DAY + 15 * MINUTE;
    CHECK(test, vshub_command(CLUB_NET_DONE, &done, sizeof done) == HUB_OK);
    CHECK_EQ_U64(test, vshub_signals(0), 0);
    CHECK_EQ_U64(test, vshub_stats.opened, 0);
    CHECK(test, vshub_sync()->op != VIVA_OP_NONE);
    done.call = vshub_sync()->call;
    done.adapter = CLUB_ADAPTER_ICASH;
    CHECK(test, vshub_command(CLUB_NET_DONE, &done, sizeof done) == HUB_OK);
    CHECK_EQ_U64(test, vshub_signals(0), 0);
    done.adapter = CLUB_ADAPTER_VIVA;
    CHECK(test, vshub_command(CLUB_NET_DONE, &done, sizeof done) == HUB_OK);
    CHECK_EQ_U64(test, vshub_signals(VIVA_ENDED), 1);
    CHECK_EQ_U64(test, vshub_stats.opened, 1);
    CHECK_EQ_U64(test, vshub_sync()->op, VIVA_OP_NONE);
}

static void t_a_rate_limit_waits_its_retry_after(ctest_t *test) {
    CHECK(test, vshub_open());
    vshub_fail(CLUB_NET_LIMITED, 429, 120, 1);
    CHECK(test, vshub_tick(NOON));
    CHECK_EQ_I64(test, vshub_sync()->retry_at_utc, NOON + 120);
    CHECK_EQ_U64(test, vshub_ticks(NOON + 2, NOON + 120, 2), 0);
    CHECK(test, vshub_tick(NOON + 120));
    CHECK_EQ_U64(test, vshub_last_call()->operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, vshub_last_call()->outcome, CLUB_NET_OK);
    CHECK_EQ_U64(test, vshub_sync()->limited_streak, 0);
}

static void t_a_call_without_an_answer_is_given_up_after_a_minute(ctest_t *test) {
    club_tick_t tick = {NOON, 0};
    CHECK(test, vshub_open());
    CHECK(test, vshub_command(CLUB_TICK, &tick, sizeof tick) == HUB_OK);
    CHECK_EQ_U64(test, vshub_sync()->op, VIVA_OP_WALLETS);
    tick.now_utc = NOON + VIVA_GIVE_UP_S - 1;
    CHECK(test, vshub_command(CLUB_TICK, &tick, sizeof tick) == HUB_OK);
    CHECK_EQ_U64(test, vshub_sync()->op, VIVA_OP_WALLETS);
    tick.now_utc = NOON + VIVA_GIVE_UP_S;
    CHECK(test, vshub_command(CLUB_TICK, &tick, sizeof tick) == HUB_OK);
    CHECK_EQ_U64(test, vshub_sync()->op, VIVA_OP_NONE);
    CHECK_EQ_U64(test, vshub_sync()->last_outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_I64(test, vshub_sync()->retry_at_utc, NOON + VIVA_GIVE_UP_S + VIVA_RETRY_BASE_S);
}

CTEST_SUITE("vivasync_trouble",
            {"a_day_of_failures_raises_once_through_notify", t_a_day_of_failures_raises_once_through_notify},
            {"not_configured_raises_nothing", t_not_configured_raises_nothing},
            {"account_off_raises_nothing", t_account_off_raises_nothing},
            {"a_new_episode_after_a_success_raises_again", t_a_new_episode_after_a_success_raises_again},
            {"a_stale_done_gives_nothing", t_a_stale_done_gives_nothing},
            {"a_rate_limit_waits_its_retry_after", t_a_rate_limit_waits_its_retry_after},
            {"a_call_without_an_answer_is_given_up_after_a_minute",
             t_a_call_without_an_answer_is_given_up_after_a_minute})
