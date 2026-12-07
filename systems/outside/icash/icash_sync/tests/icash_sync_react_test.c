#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { HTTP_TOO_MANY = 429, HTTP_OK = 200, NOTE_MISSING = 0xFF };

static icash_sync_sync image;

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static uint32_t react_tick_at(int64_t now_s, uint32_t missed) {
    icash_sync_bench_at(now_s);
    if (bench_tick_deliver(missed) != EVTEST_OK) return UINT32_MAX;
    return icash_sync_bench_outputs();
}

static void t_a_tick_without_a_time_does_nothing(ctest_t *test) {
    CHECK(test, bench_reset() && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD));
    CHECK_EQ_U64(test, react_tick_at(0, 0), 0);
    CHECK_EQ_U64(test, react_tick_at(-30, 0), 0);
    CHECK_EQ_U64(test, react_tick_at(BENCH_EVENING, 0), 2);
}

static void t_a_first_tick_starts_and_wants_one_call(ctest_t *test) {
    const uint16_t order[] = {ICASH_STARTED, ICASH_OUTCALL_WANT};
    icash_started started;
    outcall_want want;
    icash_arg arg;
    CHECK(test, bench_reset() && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD));
    CHECK_EQ_U64(test, react_tick_at(BENCH_EVENING, 0), 2);
    CHECK(test, bench_kinds(order, 2));
    CHECK(test, bench_output(ICASH_STARTED, &started, sizeof started));
    CHECK(test, bench_output(ICASH_OUTCALL_WANT, &want, sizeof want));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.call, 1);
    CHECK_EQ_U64(test, started.operation, ICASH_OP_GROUPS);
    CHECK_EQ_I64(test, arg.now_utc, BENCH_EVENING);
    CHECK_EQ_U64(test, want.call, 1);
    CHECK_EQ_U64(test, want.operation, ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, want.service, ICASH_SYNC_SERVICE);
    CHECK_EQ_U64(test, want.attempts_max, ICASH_SYNC_ATTEMPTS);
    CHECK_EQ_U64(test, want.budget_ms, ICASH_SYNC_BUDGET_LIST_MS);
    CHECK_EQ_MEM(test, want.arg, sizeof want.arg, started.arg, sizeof started.arg);
}

static void t_a_call_without_an_answer_for_a_minute_is_given_up(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_ended ended;
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_RECEIPT, &arg));
    CHECK_EQ_U64(test, react_tick_at(BENCH_EVENING + 1, 0), 0);
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, react_tick_at(BENCH_EVENING + 60, ICASH_SYNC_GIVE_UP_S - 2u), 0);
    CHECK_EQ_U64(test, react_tick_at(BENCH_EVENING + 61, ICASH_SYNC_GIVE_UP_S - 1u), 1);
    CHECK(test, bench_output(ICASH_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.call, 1);
    CHECK_EQ_U64(test, ended.operation, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(test, ended.note, ICASH_NOTE_GIVEN_UP);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, ended.http_status, 0);
}

static void t_a_tick_with_nothing_to_do_emits_nothing(ctest_t *test) {
    CHECK(test, bench_reset() && bench_quiet());
    CHECK_EQ_U64(test, react_tick_at(BENCH_EVENING, 0), 0);
}

static void t_a_detail_call_has_the_short_deadline(ctest_t *test) {
    const uint32_t receipt = 990;
    outcall_want want;
    CHECK(test, bench_reset() && bench_quiet() && bench_queued(ICASH_LISTING_COMPLETED, &receipt, 1, 0));
    CHECK_EQ_U64(test, react_tick_at(BENCH_EVENING, 0), 2);
    CHECK(test, bench_output(ICASH_OUTCALL_WANT, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(test, want.budget_ms, ICASH_SYNC_BUDGET_MS);
}

static void t_sync_now_for_this_adapter_is_one_signal_and_twice_is_once(ctest_t *test) {
    static icash_sync_sync before;
    CHECK(test, bench_reset() && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
    before = *state();
    CHECK(test, icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    CHECK(test, bench_reset() && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH + 1u));
    CHECK_EQ_U64(test, state()->pull_wanted, 0);
}

static void t_sync_now_clears_a_back_off_or_config_wait_not_a_rate_limit(ctest_t *test) {
    CHECK(test, bench_reset() && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    image = *state();
    image.left_s[ICASH_SYNC_COUNT_RETRY] = 200;
    image.retry_set = 1;
    image.last_outcome = OUTCALL_OUTCOME_LIMITED;
    CHECK(test, bench_preset(&image) && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_U64(test, state()->retry_set, 1);
    image.last_outcome = OUTCALL_OUTCOME_TIMEOUT;
    CHECK(test, bench_preset(&image) && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_U64(test, state()->retry_set, 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], 0);
    image.retry_set = 0;
    image.config_set = 1;
    image.left_s[ICASH_SYNC_COUNT_CONFIG] = 200;
    CHECK(test, bench_preset(&image) && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_U64(test, state()->config_set, 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_CONFIG], 0);
}

static void t_an_answer_to_the_call_in_flight_becomes_ended(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_done done = bench_done(ICASH_ANSWER_HTTP_ERROR, 0, 0);
    icash_ended ended;
    icash_done carried;
    outcall_done answer;
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_COMPLETED, &arg));
    answer = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_LIMITED, &done);
    answer.http_status = HTTP_TOO_MANY;
    answer.retry_after_s = 30;
    CHECK_EQ_I64(test, bench_deliver(ICASH_OUTCALL_DONE, &answer, sizeof answer, false), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 1);
    CHECK(test, bench_output(ICASH_ENDED, &ended, sizeof ended));
    memcpy(&carried, ended.done, sizeof carried);
    CHECK_EQ_U64(test, ended.call, 1);
    CHECK_EQ_U64(test, ended.operation, ICASH_OP_COMPLETED);
    CHECK_EQ_U64(test, ended.note, ICASH_NOTE_NONE);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, ended.http_status, HTTP_TOO_MANY);
    CHECK_EQ_U64(test, ended.retry_after_s, 30);
    CHECK_EQ_U64(test, carried.answer, ICASH_ANSWER_HTTP_ERROR);
}

static uint32_t react_done(const outcall_done *answer) {
    if (bench_deliver(ICASH_OUTCALL_DONE, answer, sizeof *answer, false) != EVTEST_OK) return UINT32_MAX;
    return icash_sync_bench_outputs();
}

static void t_answers_to_no_call_another_call_or_adapter_are_ignored(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    outcall_done answer;
    CHECK(test, bench_reset());
    answer = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    answer.call = 1;
    answer.operation = ICASH_OP_ITEMS;
    CHECK_EQ_U64(test, react_done(&answer), 0);
    CHECK(test, bench_in_flight(ICASH_OP_ITEMS, &arg));
    answer.call = 2;
    CHECK_EQ_U64(test, react_done(&answer), 0);
    answer.call = 1;
    answer.service = ICASH_SYNC_SERVICE + 1u;
    CHECK_EQ_U64(test, react_done(&answer), 0);
    answer.service = ICASH_SYNC_SERVICE;
    answer.operation = ICASH_OP_OPEN;
    CHECK_EQ_U64(test, react_done(&answer), 0);
    answer.operation = ICASH_OP_ITEMS;
    CHECK_EQ_U64(test, react_done(&answer), 1);
}

static uint8_t note_for_refusal(uint16_t operation, uint32_t rev, uint16_t http, uint8_t outcome) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    outcall_done answer;
    icash_ended ended;
    image = *state();
    image.operation = ICASH_SYNC_OPERATION_NONE;
    arg.item_id = BENCH_CHANGE;
    arg.rev = rev;
    if (!bench_preset(&image) || !bench_in_flight(operation, &arg)) return NOTE_MISSING;
    answer = icash_sync_bench_outcall_done(outcome, NULL);
    answer.http_status = http;
    if (react_done(&answer) != 1 || !bench_output(ICASH_ENDED, &ended, sizeof ended)) return NOTE_MISSING;
    return ended.note;
}

static void t_a_refused_build_of_a_push_that_moved_on_is_stale(ctest_t *test) {
    CHECK(test, bench_reset() && bench_pos_item(BENCH_KEY, BENCH_POS_ID));
    CHECK(test, bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_UPDATE));
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_UPDATE, BENCH_REV - 1u, 0, OUTCALL_OUTCOME_REFUSED), ICASH_NOTE_STALE);
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_ADD, BENCH_REV, 0, OUTCALL_OUTCOME_REFUSED), ICASH_NOTE_STALE);
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_UPDATE, BENCH_REV, 0, OUTCALL_OUTCOME_REFUSED),
                 ICASH_NOTE_NOT_CONFIGURED);
    CHECK(test, bench_pos_change_failed(BENCH_CHANGE));
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_UPDATE, BENCH_REV, 0, OUTCALL_OUTCOME_REFUSED), ICASH_NOTE_STALE);
    CHECK(test, bench_pos_change_done(BENCH_CHANGE, BENCH_KEY, BENCH_POS_ID));
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_UPDATE, BENCH_REV, 0, OUTCALL_OUTCOME_REFUSED), ICASH_NOTE_STALE);
}

static void t_other_refusals_read_as_not_configured_or_as_answers(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_done done = bench_done(ICASH_ANSWER_API_ERROR, 0, 0);
    outcall_done answer;
    icash_ended ended;
    CHECK(test, bench_reset());
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_ITEMS, 0, 0, OUTCALL_OUTCOME_REFUSED), ICASH_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_ITEMS, 0, 0, OUTCALL_OUTCOME_NOT_CONFIGURED),
                 ICASH_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_ITEMS, 0, HTTP_OK, OUTCALL_OUTCOME_REFUSED), ICASH_NOTE_NONE);
    CHECK_EQ_U64(test, note_for_refusal(ICASH_OP_ITEMS, 0, 0, OUTCALL_OUTCOME_TIMEOUT), ICASH_NOTE_NONE);
    image = *state();
    image.operation = ICASH_SYNC_OPERATION_NONE;
    CHECK(test, bench_preset(&image) && bench_in_flight(ICASH_OP_OPEN, &arg));
    answer = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_REFUSED, &done);
    CHECK_EQ_U64(test, react_done(&answer), 1);
    CHECK(test, bench_output(ICASH_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.note, ICASH_NOTE_NONE);
}

static icash_listed good_listed(void) {
    const uint32_t ids[] = {300, 301};
    return bench_listed(ICASH_LISTING_COMPLETED, ids, 2, 0);
}

static uint32_t react_listed(const icash_listed *listed) {
    if (bench_deliver(ICASH_LISTED, listed, sizeof *listed, true) != EVTEST_OK) return UINT32_MAX;
    return icash_sync_bench_outputs();
}

static void t_a_bad_listing_is_dropped_for_each_reason(ctest_t *test) {
    icash_listed listed = good_listed();
    CHECK(test, bench_reset());
    CHECK_EQ_U64(test, react_listed(&listed), 1);
    listed.listing = ICASH_LISTING_OPEN + 1u;
    CHECK_EQ_U64(test, react_listed(&listed), 0);
    listed = good_listed();
    listed.count = ICASH_LISTED_IDS + 1u;
    CHECK_EQ_U64(test, react_listed(&listed), 0);
    listed = good_listed();
    listed.ids[1] = 0;
    CHECK_EQ_U64(test, react_listed(&listed), 0);
    listed = good_listed();
    listed.ids[5] = 9;
    CHECK_EQ_U64(test, react_listed(&listed), 0);
    listed = good_listed();
    listed.flags = ICASH_LISTED_FLAGS_MAX + 1u;
    CHECK_EQ_U64(test, react_listed(&listed), 0);
}

static void t_a_completed_listing_queues_what_needs_a_fetch(ctest_t *test) {
    const uint32_t ids[] = {300, 301, 302, 301};
    icash_listed listed = bench_listed(ICASH_LISTING_COMPLETED, ids, 4, ICASH_LISTED_END);
    icash_queued queued;
    CHECK(test, bench_reset() && bench_sales_receipt(301, MONEY_RECEIPT_COMPLETE, BENCH_EVENING));
    CHECK_EQ_U64(test, react_listed(&listed), 1);
    CHECK(test, bench_output(ICASH_QUEUED, &queued, sizeof queued));
    CHECK_EQ_U64(test, queued.listing, ICASH_LISTING_COMPLETED);
    CHECK_EQ_U64(test, queued.count, 2);
    CHECK_EQ_U64(test, queued.ids[0], 300);
    CHECK_EQ_U64(test, queued.ids[1], 302);
    CHECK_EQ_U64(test, queued.overflow, 0);
    listed = bench_listed(ICASH_LISTING_COMPLETED, &ids[1], 1, 0);
    CHECK_EQ_U64(test, react_listed(&listed), 0);
}

static bool queue_filled(uint32_t length) {
    image = *state();
    for (uint32_t index = 0; index < length; index++) image.queue[index] = 60000 + index;
    image.queue_len = (uint16_t)length;
    return bench_preset(&image);
}

static void t_a_completed_listing_that_does_not_fit_reports_overflow(ctest_t *test) {
    const uint32_t ids[] = {300, 301, 302};
    icash_listed listed = bench_listed(ICASH_LISTING_COMPLETED, ids, 3, 0);
    icash_queued queued;
    CHECK(test, bench_reset() && queue_filled(ICASH_SYNC_QUEUE_CAP - 1u));
    CHECK_EQ_U64(test, react_listed(&listed), 1);
    CHECK(test, bench_output(ICASH_QUEUED, &queued, sizeof queued));
    CHECK_EQ_U64(test, queued.count, 1);
    CHECK_EQ_U64(test, queued.overflow, 1);
    CHECK(test, queue_filled(ICASH_SYNC_QUEUE_CAP));
    CHECK_EQ_U64(test, react_listed(&listed), 1);
    CHECK(test, bench_output(ICASH_QUEUED, &queued, sizeof queued));
    CHECK_EQ_U64(test, queued.count, 0);
    CHECK_EQ_U64(test, queued.overflow, 1);
}

static void t_a_record_the_module_does_not_handle_is_not_handled(ctest_t *test) {
    const uint32_t ids[] = {300};
    icash_queued queued = {.listing = ICASH_LISTING_COMPLETED, .count = 1, .ids = {300}};
    CHECK(test, bench_reset());
    CHECK_EQ_I64(test, bench_deliver(ICASH_QUEUED, &queued, sizeof queued, false), EVTEST_NOT_HANDLED);
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, ids, 1, 0));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 1);
}

CTEST_SUITE("icash_sync_react",
            {"a_tick_without_a_time_does_nothing", t_a_tick_without_a_time_does_nothing},
            {"a_first_tick_starts_and_wants_one_call", t_a_first_tick_starts_and_wants_one_call},
            {"a_call_without_an_answer_for_a_minute_is_given_up", t_a_call_without_an_answer_for_a_minute_is_given_up},
            {"a_tick_with_nothing_to_do_emits_nothing", t_a_tick_with_nothing_to_do_emits_nothing},
            {"a_detail_call_has_the_short_deadline", t_a_detail_call_has_the_short_deadline},
            {"sync_now_for_this_adapter_is_one_signal_and_twice_is_once",
             t_sync_now_for_this_adapter_is_one_signal_and_twice_is_once},
            {"sync_now_clears_a_back_off_or_config_wait_not_a_rate_limit",
             t_sync_now_clears_a_back_off_or_config_wait_not_a_rate_limit},
            {"an_answer_to_the_call_in_flight_becomes_ended", t_an_answer_to_the_call_in_flight_becomes_ended},
            {"answers_to_no_call_another_call_or_adapter_are_ignored",
             t_answers_to_no_call_another_call_or_adapter_are_ignored},
            {"a_refused_build_of_a_push_that_moved_on_is_stale", t_a_refused_build_of_a_push_that_moved_on_is_stale},
            {"other_refusals_read_as_not_configured_or_as_answers", t_other_refusals_read_as_not_configured_or_as_answers},
            {"a_bad_listing_is_dropped_for_each_reason", t_a_bad_listing_is_dropped_for_each_reason},
            {"a_completed_listing_queues_what_needs_a_fetch", t_a_completed_listing_queues_what_needs_a_fetch},
            {"a_completed_listing_that_does_not_fit_reports_overflow",
             t_a_completed_listing_that_does_not_fit_reports_overflow},
            {"a_record_the_module_does_not_handle_is_not_handled", t_a_record_the_module_does_not_handle_is_not_handled})
