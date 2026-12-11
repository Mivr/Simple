#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { NOON = BENCH_NOON, DAY = BENCH_DAY, HTTP_OK = 200, TITLE_BYTES = 17, COMMANDS = 31, RETRY_AFTER = 9 };

static viva_sync_sync image;
static viva_sync_sync before;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static uint32_t tick_outputs(uint32_t missed) {
    if (viva_sync_bench_tick_deliver(missed) != EVTEST_OK) return UINT32_MAX;
    return viva_sync_bench_outputs();
}

static uint32_t done_outputs(const outcall_done *done) {
    if (viva_sync_bench_deliver(VIVA_OUTCALL_DONE, done, sizeof *done, false) != EVTEST_OK) return UINT32_MAX;
    return viva_sync_bench_outputs();
}

static bool failing_for(uint32_t age_s, int32_t night) {
    image = *state();
    image.failing = 1;
    image.night_known = 1;
    image.failing_night = night;
    image.failing_age_s = age_s;
    return viva_sync_bench_preset(&image);
}

static uint32_t failure_done(uint16_t operation, uint8_t outcome) {
    outcall_done done;
    if (!bench_call(operation)) return UINT32_MAX;
    done = bench_outcall_done(outcome, NULL);
    done.done_arg[0] = 1;
    return done_outputs(&done);
}

static void t_a_tick_without_a_time_does_nothing(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    viva_sync_bench_at(0);
    CHECK_EQ_U64(test, tick_outputs(0), 0);
    CHECK_EQ_U64(test, tick_outputs(5), 0);
}

static void t_an_idle_tick_starts_the_picked_call(ctest_t *test) {
    viva_started started;
    viva_started picked;
    outcall_want want;
    CHECK(test, viva_sync_bench_reset() && bench_pick_in(0, &picked));
    CHECK_EQ_U64(test, tick_outputs(0), 2);
    CHECK_EQ_U64(test, bench_output_kind(0), VIVA_STARTED);
    CHECK(test, viva_sync_bench_output(VIVA_STARTED, &started, sizeof started));
    CHECK(test, viva_sync_bench_output(VIVA_OUTCALL_WANT, &want, sizeof want));
    CHECK_EQ_MEM(test, &started, sizeof started, &picked, sizeof picked);
    CHECK_EQ_U64(test, want.call, 1);
    CHECK_EQ_U64(test, want.service, VIVA_SYNC_SERVICE);
    CHECK_EQ_U64(test, want.operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, want.budget_ms, VIVA_SYNC_BUDGET_MS);
    CHECK_EQ_U64(test, want.attempts_max, VIVA_SYNC_ATTEMPTS);
    CHECK_EQ_MEM(test, want.arg, sizeof want.arg, picked.arg, sizeof picked.arg);
}

static void t_a_call_in_flight_is_given_up_after_a_minute(ctest_t *test) {
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_BENEFICIARIES));
    CHECK_EQ_U64(test, tick_outputs(VIVA_SYNC_GIVE_UP_S - 2u), 0);
    CHECK_EQ_U64(test, tick_outputs(VIVA_SYNC_GIVE_UP_S - 1u), 1);
    CHECK(test, viva_sync_bench_output(VIVA_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.call, 1);
    CHECK_EQ_U64(test, ended.operation, VIVA_OP_BENEFICIARIES);
    CHECK_EQ_U64(test, ended.note, VIVA_NOTE_GIVEN_UP);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, ended.http_status, 0);
}

static void t_an_idle_tick_with_nothing_due_does_nothing(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.left_s[VIVA_SYNC_COUNT_RETRY] = 10;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, tick_outputs(0), 0);
}

static void t_sync_now_for_another_adapter_does_nothing(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    before = *state();
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_U64(test, state()->pass_wanted, 1);
}

static void t_a_done_for_another_call_or_adapter_gives_nothing(ctest_t *test) {
    outcall_done done;
    CHECK(test, viva_sync_bench_reset() && failing_for(2 * DAY, bench_night(NOON)));
    done = bench_outcall_done(OUTCALL_OUTCOME_TIMEOUT, NULL);
    CHECK_EQ_U64(test, done_outputs(&done), 0);
    CHECK(test, bench_call(VIVA_OP_WALLETS));
    done = bench_outcall_done(OUTCALL_OUTCOME_TIMEOUT, NULL);
    done.call = 7;
    CHECK_EQ_U64(test, done_outputs(&done), 0);
    done = bench_outcall_done(OUTCALL_OUTCOME_TIMEOUT, NULL);
    done.service = VIVA_SYNC_SERVICE + 1u;
    CHECK_EQ_U64(test, done_outputs(&done), 0);
    done = bench_outcall_done(OUTCALL_OUTCOME_TIMEOUT, NULL);
    done.operation = VIVA_OP_SALES;
    CHECK_EQ_U64(test, done_outputs(&done), 0);
}

static void t_a_done_becomes_an_ended_copy(ctest_t *test) {
    viva_done answer = viva_sync_bench_done(VIVA_ANSWER_DATA, 0, 15);
    outcall_done done;
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_SALES));
    answer.to_utc = NOON;
    done = bench_outcall_done(OUTCALL_OUTCOME_OK, &answer);
    done.http_status = HTTP_OK;
    done.commands = COMMANDS;
    done.retry_after_s = RETRY_AFTER;
    CHECK_EQ_U64(test, done_outputs(&done), 1);
    CHECK(test, viva_sync_bench_output(VIVA_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.call, 1);
    CHECK_EQ_U64(test, ended.operation, VIVA_OP_SALES);
    CHECK_EQ_U64(test, ended.note, VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, ended.http_status, HTTP_OK);
    CHECK_EQ_U64(test, ended.retry_after_s, RETRY_AFTER);
    CHECK_EQ_U64(test, ended.commands, COMMANDS);
    CHECK_EQ_MEM(test, ended.done, sizeof ended.done, &answer, sizeof answer);
}

static uint8_t note_after(uint16_t operation, uint8_t outcome, uint16_t http, uint8_t arg_byte) {
    outcall_done done;
    viva_ended ended;
    if (!viva_sync_bench_reset() || !bench_call(operation)) return UINT8_MAX;
    done = bench_outcall_done(outcome, NULL);
    done.http_status = http;
    done.done_arg[0] = arg_byte;
    if (done_outputs(&done) == 0 || !viva_sync_bench_output(VIVA_ENDED, &ended, sizeof ended)) return UINT8_MAX;
    return ended.note;
}

static void t_a_refused_build_is_noted_not_configured_or_account_off(ctest_t *test) {
    CHECK_EQ_U64(test, note_after(VIVA_OP_SALES, OUTCALL_OUTCOME_REFUSED, 0, 0), VIVA_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_after(VIVA_OP_WALLETS, OUTCALL_OUTCOME_REFUSED, 0, 0), VIVA_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_after(VIVA_OP_BENEFICIARIES, OUTCALL_OUTCOME_REFUSED, 0, 0), VIVA_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_after(VIVA_OP_ACCOUNT_TXNS, OUTCALL_OUTCOME_REFUSED, 0, 0), VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, note_after(VIVA_OP_ACCOUNT_TXNS, OUTCALL_OUTCOME_NOT_CONFIGURED, 0, 0), VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, note_after(VIVA_OP_TOKEN, OUTCALL_OUTCOME_REFUSED, 0, 0), VIVA_NOTE_ACCOUNT_OFF);
    CHECK_EQ_U64(test, note_after(VIVA_OP_WALLETS, OUTCALL_OUTCOME_NOT_CONFIGURED, 0, 0), VIVA_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_after(VIVA_OP_TOKEN, OUTCALL_OUTCOME_NOT_CONFIGURED, 0, 0), VIVA_NOTE_ACCOUNT_OFF);
}

static void t_a_refusal_after_an_exchange_is_no_note(ctest_t *test) {
    CHECK_EQ_U64(test, note_after(VIVA_OP_SALES, OUTCALL_OUTCOME_REFUSED, HTTP_OK, 0), VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, note_after(VIVA_OP_SALES, OUTCALL_OUTCOME_REFUSED, 0, 1), VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, note_after(VIVA_OP_ACCOUNT_TXNS, OUTCALL_OUTCOME_UNREACHABLE, 0, 0), VIVA_NOTE_NONE);
}

static void t_a_failure_after_a_day_of_failures_raises_one_notification(ctest_t *test) {
    struct {
        notify_raise head;
        char title[TITLE_BYTES];
    } raise;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    int32_t night = bench_night(NOON - DAY);
    CHECK(test, viva_sync_bench_reset() && failing_for(DAY, night));
    CHECK_EQ_U64(test, failure_done(VIVA_OP_SALES, OUTCALL_OUTCOME_UNREACHABLE), 2);
    CHECK_EQ_U64(test, bench_output_kind(0), VIVA_ENDED);
    CHECK_EQ_U64(test, bench_output_kind(1), OUTSIDE_FOREIGN_NOTIFY_RAISE);
    CHECK(test, viva_sync_bench_output(OUTSIDE_FOREIGN_NOTIFY_RAISE, &raise, sizeof raise.head + TITLE_BYTES));
    viva_sync_failing_subject(night, subject);
    CHECK_EQ_U64(test, raise.head.kind, VIVA_NOTIFY_ADAPTER_FAILING);
    CHECK_EQ_U64(test, raise.head.title_bytes, TITLE_BYTES);
    CHECK_EQ_I64(test, raise.head.night, 0);
    CHECK_EQ_I64(test, raise.head.amount_cents, 0);
    CHECK_EQ_MEM(test, raise.head.subject, sizeof subject, subject, sizeof subject);
    CHECK_EQ_MEM(test, raise.title, TITLE_BYTES, "Viva sync failing", TITLE_BYTES);
}

static void t_no_notification_before_a_day(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && failing_for(DAY - 1u, bench_night(NOON)));
    CHECK_EQ_U64(test, failure_done(VIVA_OP_SALES, OUTCALL_OUTCOME_UNREACHABLE), 1);
    CHECK(test, viva_sync_bench_reset());
    CHECK_EQ_U64(test, failure_done(VIVA_OP_SALES, OUTCALL_OUTCOME_UNREACHABLE), 1);
}

static void t_no_notification_when_one_was_raised_for_the_episode(ctest_t *test) {
    int32_t night = bench_night(NOON - 2 * DAY);
    CHECK(test, viva_sync_bench_reset() && failing_for(2 * DAY, night));
    CHECK_EQ_I64(test, viva_sync_bench_opened(night), EVTEST_OK);
    CHECK(test, viva_sync_raised(state(), night));
    CHECK_EQ_U64(test, failure_done(VIVA_OP_WALLETS, OUTCALL_OUTCOME_BAD_ANSWER), 1);
    CHECK(test, failing_for(3 * DAY, night - 1));
    CHECK_EQ_U64(test, failure_done(VIVA_OP_WALLETS, OUTCALL_OUTCOME_BAD_ANSWER), 2);
}

static void t_no_notification_for_success_not_configured_or_account_off(ctest_t *test) {
    outcall_done done;
    CHECK(test, viva_sync_bench_reset() && failing_for(2 * DAY, bench_night(NOON)) && bench_call(VIVA_OP_WALLETS));
    done = bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    done.http_status = HTTP_OK;
    CHECK_EQ_U64(test, done_outputs(&done), 1);
    done = bench_outcall_done(OUTCALL_OUTCOME_REFUSED, NULL);
    CHECK_EQ_U64(test, done_outputs(&done), 1);
    CHECK(test, viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_UNREACHABLE) && bench_call(VIVA_OP_ACCOUNT_TXNS));
    done = bench_outcall_done(OUTCALL_OUTCOME_REFUSED, NULL);
    CHECK_EQ_U64(test, done_outputs(&done), 1);
}

CTEST_SUITE("viva_sync_react",
            {"a_tick_without_a_time_does_nothing", t_a_tick_without_a_time_does_nothing},
            {"an_idle_tick_starts_the_picked_call", t_an_idle_tick_starts_the_picked_call},
            {"a_call_in_flight_is_given_up_after_a_minute", t_a_call_in_flight_is_given_up_after_a_minute},
            {"an_idle_tick_with_nothing_due_does_nothing", t_an_idle_tick_with_nothing_due_does_nothing},
            {"sync_now_for_another_adapter_does_nothing", t_sync_now_for_another_adapter_does_nothing},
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
             t_no_notification_for_success_not_configured_or_account_off})
