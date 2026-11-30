#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivasync/tests/vsfx.h"

enum { NOON = VSFX_WINTER_NOON, HOUR = VSFX_HOUR, DAY = VSFX_DAY };

static void in_flight(uint16_t operation, int64_t now) {
    viva_arg_t arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = now;
    arg.page = operation == VIVA_OP_ACCOUNT_TXNS ? 1 : 0;
    vsfx_fold_started(vsfx_sync()->call + 1u, operation, &arg);
}

static void wanted_everything(void) {
    vsfx_sync()->pass_wanted = 1;
    vsfx_sync()->wallets_wanted = 1;
    vsfx_sync()->beneficiaries_wanted = 1;
    vsfx_sync()->account_wanted = 1;
}

static void failing_since(int64_t since) {
    vsfx_sync()->failing_since_utc = since;
}

static void t_a_tick_without_a_time_does_nothing(ctest_t *test) {
    vsfx_reset();
    CHECK_EQ_U64(test, vsfx_tick(0), 0);
    CHECK_EQ_U64(test, vsfx_tick(-5), 0);
}

static void t_an_idle_tick_starts_the_picked_call(ctest_t *test) {
    viva_started_t started, picked;
    club_net_wanted_t wanted;
        vsfx_reset();
    CHECK(test, vsfx_pick(NOON, &picked));
    CHECK_EQ_U64(test, vsfx_tick(NOON), 2);
    CHECK(test, vsfx_payload(0, VIVA_STARTED, &started, sizeof started));
    CHECK(test, vsfx_payload(1, CLUB_NET_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_MEM(test, &started, sizeof started, &picked, sizeof picked);
    CHECK_EQ_U64(test, wanted.call, 1);
    CHECK_EQ_U64(test, wanted.op, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, wanted.adapter, CLUB_ADAPTER_VIVA);
    CHECK_EQ_U64(test, wanted.deadline_ms, VIVA_DEADLINE_MS);
    CHECK_EQ_MEM(test, wanted.arg, sizeof wanted.arg, &picked.arg, sizeof picked.arg);
}

static void t_a_call_in_flight_is_given_up_after_a_minute(ctest_t *test) {
    viva_ended_t ended;
        vsfx_reset();
    in_flight(VIVA_OP_BENEFICIARIES, NOON);
    CHECK_EQ_U64(test, vsfx_tick(NOON + VIVA_GIVE_UP_S - 1), 0);
    CHECK_EQ_U64(test, vsfx_tick(NOON + VIVA_GIVE_UP_S), 1);
    CHECK(test, vsfx_payload(0, VIVA_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.call, 1);
    CHECK_EQ_U64(test, ended.op, VIVA_OP_BENEFICIARIES);
    CHECK_EQ_U64(test, ended.note, VIVA_NOTE_GIVEN_UP);
    CHECK_EQ_U64(test, ended.outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(test, ended.http_status, 0);
    CHECK_EQ_I64(test, ended.now_utc, NOON + VIVA_GIVE_UP_S);
}

static void t_an_idle_tick_with_nothing_due_does_nothing(ctest_t *test) {
    vsfx_reset();
    vsfx_sync()->retry_at_utc = NOON + 10;
    CHECK_EQ_U64(test, vsfx_tick(NOON), 0);
}

static void t_sync_now_for_another_adapter_does_nothing(ctest_t *test) {
    vsfx_reset();
    CHECK_EQ_U64(test, vsfx_sync_now(CLUB_ADAPTER_ICASH), 0);
    CHECK_EQ_U64(test, vsfx_sync_now(CLUB_ADAPTER_VIVA), 1);
    CHECK_EQ_U64(test, (vsfx_sync_now(CLUB_ADAPTER_VIVA), vsfx_type_at(0)), VIVA_SYNC_REQUESTED);
}

static void t_sync_now_asks_only_when_it_would_change_something(ctest_t *test) {
    vsfx_reset();
    wanted_everything();
    CHECK_EQ_U64(test, vsfx_sync_now(CLUB_ADAPTER_VIVA), 0);
    vsfx_sync()->retry_at_utc = NOON;
    vsfx_sync()->last_outcome = CLUB_NET_LIMITED;
    CHECK_EQ_U64(test, vsfx_sync_now(CLUB_ADAPTER_VIVA), 0);
    vsfx_sync()->last_outcome = CLUB_NET_TIMEOUT;
    CHECK_EQ_U64(test, vsfx_sync_now(CLUB_ADAPTER_VIVA), 1);
    vsfx_sync()->retry_at_utc = 0;
    vsfx_sync()->config_retry_utc = NOON;
    CHECK_EQ_U64(test, vsfx_sync_now(CLUB_ADAPTER_VIVA), 1);
    vsfx_sync()->config_retry_utc = 0;
    vsfx_sync()->account_off = 1;
    CHECK_EQ_U64(test, vsfx_sync_now(CLUB_ADAPTER_VIVA), 1);
    vsfx_sync()->account_off = 0;
    vsfx_sync()->beneficiaries_wanted = 0;
    CHECK_EQ_U64(test, vsfx_sync_now(CLUB_ADAPTER_VIVA), 1);
}

static void t_a_done_for_another_call_or_adapter_gives_nothing(ctest_t *test) {
    club_net_done_t done;
    vsfx_reset();
    failing_since(NOON - 2 * DAY);
    done = vsfx_net_done(CLUB_NET_TIMEOUT, 0, NOON);
    CHECK_EQ_U64(test, vsfx_done(&done), 0);
    in_flight(VIVA_OP_WALLETS, NOON);
    done = vsfx_net_done(CLUB_NET_TIMEOUT, 0, NOON);
    done.call = 7;
    CHECK_EQ_U64(test, vsfx_done(&done), 0);
    done = vsfx_net_done(CLUB_NET_TIMEOUT, 0, NOON);
    done.adapter = CLUB_ADAPTER_D1;
    CHECK_EQ_U64(test, vsfx_done(&done), 0);
}

static void t_a_done_becomes_an_ended_copy(ctest_t *test) {
    club_net_done_t done;
    viva_ended_t ended;
    viva_done_t answer;
        vsfx_reset();
    in_flight(VIVA_OP_SALES, NOON);
    done = vsfx_net_done(CLUB_NET_OK, 200, NOON + 1);
    done.commands = 31;
    done.retry_after_s = 9;
    memset(&answer, 0, sizeof answer);
    answer.rows = 15;
    answer.to_utc = NOON;
    answer.answer = VIVA_ANSWER_DATA;
    memcpy(done.arg, &answer, sizeof answer);
    CHECK_EQ_U64(test, vsfx_done(&done), 1);
    CHECK(test, vsfx_payload(0, VIVA_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.call, 1);
    CHECK_EQ_U64(test, ended.op, VIVA_OP_SALES);
    CHECK_EQ_U64(test, ended.note, VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, ended.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(test, ended.http_status, 200);
    CHECK_EQ_U64(test, ended.retry_after_s, 9);
    CHECK_EQ_U64(test, ended.commands, 31);
    CHECK_EQ_I64(test, ended.now_utc, NOON + 1);
    CHECK_EQ_MEM(test, &ended.done, sizeof ended.done, &answer, sizeof answer);
}

static uint8_t note_after(uint16_t operation, uint8_t outcome, uint16_t http, uint8_t arg_byte) {
    club_net_done_t done;
    viva_ended_t ended;
        vsfx_reset();
    in_flight(operation, NOON);
    done = vsfx_net_done(outcome, http, NOON);
    done.arg[0] = arg_byte;
    if (vsfx_done(&done) == 0 || !vsfx_payload(0, VIVA_ENDED, &ended, sizeof ended)) return 0xFF;
    return ended.note;
}

static void t_a_refused_build_is_noted_not_configured_or_account_off(ctest_t *test) {
    CHECK_EQ_U64(test, note_after(VIVA_OP_SALES, CLUB_NET_REFUSED, 0, 0), VIVA_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_after(VIVA_OP_WALLETS, CLUB_NET_REFUSED, 0, 0), VIVA_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_after(VIVA_OP_BENEFICIARIES, CLUB_NET_REFUSED, 0, 0), VIVA_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_after(VIVA_OP_ACCOUNT_TXNS, CLUB_NET_REFUSED, 0, 0), VIVA_NOTE_ACCOUNT_OFF);
    CHECK_EQ_U64(test, note_after(VIVA_OP_WALLETS, CLUB_NET_NOT_CONFIGURED, 0, 0), VIVA_NOTE_NOT_CONFIGURED);
}

static void t_a_refusal_after_an_exchange_is_no_note(ctest_t *test) {
    CHECK_EQ_U64(test, note_after(VIVA_OP_SALES, CLUB_NET_REFUSED, 200, 0), VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, note_after(VIVA_OP_SALES, CLUB_NET_REFUSED, 0, 1), VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, note_after(VIVA_OP_ACCOUNT_TXNS, CLUB_NET_UNREACHABLE, 0, 0), VIVA_NOTE_NONE);
}

static size_t failure_done(uint16_t operation, uint8_t outcome, int64_t now) {
    club_net_done_t done;
    in_flight(operation, now - 1);
    done = vsfx_net_done(outcome, 0, now);
    done.arg[0] = 1;
    return vsfx_done(&done);
}

static void t_a_failure_after_a_day_of_failures_raises_one_notification(ctest_t *test) {
    notify_raise_t raise;
    uint8_t subject[CLUB_ID_BYTES];
        vsfx_reset();
    failing_since(NOON - DAY);
    CHECK_EQ_U64(test, failure_done(VIVA_OP_SALES, CLUB_NET_UNREACHABLE, NOON), 2);
    CHECK_EQ_U64(test, vsfx_type_at(0), VIVA_ENDED);
    CHECK(test, vsfx_payload(1, NOTIFY_RAISE, &raise, sizeof raise));
    viva_failing_subject(NOON - DAY, subject);
    CHECK_EQ_U64(test, raise.kind, NOTIFY_KIND_ADAPTER_FAILING);
    CHECK_EQ_U64(test, raise.subsystem, 0x0D);
    CHECK_EQ_I64(test, raise.night, 0);
    CHECK_EQ_U64(test, raise.raised_utc, (uint32_t)NOON);
    CHECK_EQ_MEM(test, raise.subject, CLUB_ID_BYTES, subject, CLUB_ID_BYTES);
    CHECK_EQ_I64(test, raise.amount_cents, 0);
    CHECK_EQ_STR(test, raise.title, "Viva sync failing");
    CHECK(test, notify_raise_ok(&raise));
}

static void t_no_notification_before_a_day(ctest_t *test) {
    vsfx_reset();
    failing_since(NOON - DAY + 1);
    CHECK_EQ_U64(test, failure_done(VIVA_OP_SALES, CLUB_NET_UNREACHABLE, NOON), 1);
    vsfx_reset();
    CHECK_EQ_U64(test, failure_done(VIVA_OP_SALES, CLUB_NET_UNREACHABLE, NOON), 1);
}

static void t_no_notification_when_one_was_raised_for_the_episode(ctest_t *test) {
    uint8_t subject[CLUB_ID_BYTES];
    vsfx_reset();
    failing_since(NOON - 2 * DAY);
    viva_failing_subject(NOON - 2 * DAY, subject);
    vsfx_open_notification(NOTIFY_KIND_ADAPTER_FAILING, subject);
    CHECK_EQ_U64(test, failure_done(VIVA_OP_WALLETS, CLUB_NET_BAD_ANSWER, NOON), 1);
    failing_since(NOON - 3 * DAY);
    CHECK_EQ_U64(test, failure_done(VIVA_OP_WALLETS, CLUB_NET_BAD_ANSWER, NOON), 2);
}

static void t_no_notification_for_success_not_configured_or_account_off(ctest_t *test) {
    club_net_done_t done;
    vsfx_reset();
    failing_since(NOON - 2 * DAY);
    in_flight(VIVA_OP_WALLETS, NOON);
    done = vsfx_net_done(CLUB_NET_OK, 200, NOON);
    CHECK_EQ_U64(test, vsfx_done(&done), 1);
    done = vsfx_net_done(CLUB_NET_REFUSED, 0, NOON);
    CHECK_EQ_U64(test, vsfx_done(&done), 1);
    in_flight(VIVA_OP_ACCOUNT_TXNS, NOON);
    done = vsfx_net_done(CLUB_NET_REFUSED, 0, NOON);
    CHECK_EQ_U64(test, vsfx_done(&done), 1);
}

static void t_bad_arguments_emit_nothing(ctest_t *test) {
    const void *empty[] = {NULL, NULL, NULL, NULL};
    club_tick_t tick = {NOON, 0};
    ev_t input = vsfx_event(CLUB_TICK, &tick, sizeof tick);
    static ev_t events[VSFX_EMIT_CAP];
    rx_emit_t out = {events, 0, VSFX_EMIT_CAP};
    viva_react_tick(empty, &input, &out);
    viva_react_tick(NULL, &input, &out);
    viva_react_done(empty, &input, &out);
    viva_react_done(NULL, &input, &out);
    CHECK_EQ_U64(test, out.n, 0);
}

CTEST_SUITE("vivasync_react",
            {"a_tick_without_a_time_does_nothing", t_a_tick_without_a_time_does_nothing},
            {"an_idle_tick_starts_the_picked_call", t_an_idle_tick_starts_the_picked_call},
            {"a_call_in_flight_is_given_up_after_a_minute", t_a_call_in_flight_is_given_up_after_a_minute},
            {"an_idle_tick_with_nothing_due_does_nothing", t_an_idle_tick_with_nothing_due_does_nothing},
            {"sync_now_for_another_adapter_does_nothing", t_sync_now_for_another_adapter_does_nothing},
            {"sync_now_asks_only_when_it_would_change_something",
             t_sync_now_asks_only_when_it_would_change_something},
            {"a_done_for_another_call_or_adapter_gives_nothing", t_a_done_for_another_call_or_adapter_gives_nothing},
            {"a_done_becomes_an_ended_copy", t_a_done_becomes_an_ended_copy},
            {"a_refused_build_is_noted_not_configured_or_account_off",
             t_a_refused_build_is_noted_not_configured_or_account_off},
            {"a_refusal_after_an_exchange_is_no_note", t_a_refusal_after_an_exchange_is_no_note},
            {"a_failure_after_a_day_of_failures_raises_one_notification",
             t_a_failure_after_a_day_of_failures_raises_one_notification},
            {"no_notification_before_a_day", t_no_notification_before_a_day},
            {"no_notification_when_one_was_raised_for_the_episode",
             t_no_notification_when_one_was_raised_for_the_episode},
            {"no_notification_for_success_not_configured_or_account_off",
             t_no_notification_for_success_not_configured_or_account_off},
            {"bad_arguments_emit_nothing", t_bad_arguments_emit_nothing})
