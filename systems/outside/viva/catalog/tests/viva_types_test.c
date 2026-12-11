#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

static void t_the_argument_is_56_bytes_as_in_the_want_and_the_go(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(viva_arg), 56);
    CHECK_EQ_U64(test, VIVA_ARG_BYTES, OUTCALL_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_want *)0)->arg), VIVA_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_go *)0)->arg), VIVA_ARG_BYTES);
}

static void t_the_done_is_48_bytes_as_in_the_result_and_the_done(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(viva_done), 48);
    CHECK_EQ_U64(test, VIVA_DONE_BYTES, OUTCALL_DONE_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_done *)0)->done_arg), VIVA_DONE_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_result *)0)->done_arg), VIVA_DONE_BYTES);
}

static void t_the_argument_keeps_its_old_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(viva_arg, now_utc), 0);
    CHECK_EQ_U64(test, offsetof(viva_arg, from_utc), 8);
    CHECK_EQ_U64(test, offsetof(viva_arg, to_utc), 16);
    CHECK_EQ_U64(test, offsetof(viva_arg, mark_utc), 24);
    CHECK_EQ_U64(test, offsetof(viva_arg, pass_to_utc), 32);
    CHECK_EQ_U64(test, offsetof(viva_arg, wallet), 40);
    CHECK_EQ_U64(test, offsetof(viva_arg, page), 48);
    CHECK_EQ_U64(test, offsetof(viva_arg, flags), 52);
}

static void t_the_done_keeps_its_old_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(viva_done, newest_utc), 0);
    CHECK_EQ_U64(test, offsetof(viva_done, from_utc), 8);
    CHECK_EQ_U64(test, offsetof(viva_done, to_utc), 16);
    CHECK_EQ_U64(test, offsetof(viva_done, rows), 24);
    CHECK_EQ_U64(test, offsetof(viva_done, put), 28);
    CHECK_EQ_U64(test, offsetof(viva_done, skipped), 32);
    CHECK_EQ_U64(test, offsetof(viva_done, error_code), 36);
    CHECK_EQ_U64(test, offsetof(viva_done, answer), 40);
    CHECK_EQ_U64(test, offsetof(viva_done, flags), 41);
}

static void t_a_window_survives_a_round_trip_through_each_record(ctest_t *test) {
    viva_arg arg = {.now_utc = INT64_MAX, .from_utc = INT64_MIN, .to_utc = 7, .mark_utc = -1, .pass_to_utc = 9,
                    .wallet = UINT64_MAX, .page = UINT32_MAX, .flags = VIVA_ARG_FIRST_WINDOW};
    viva_started started = {0};
    viva_pull_again again = {0};
    viva_parse_next next = {0};
    viva_arg back = {0};
    memcpy(started.arg, &arg, sizeof arg);
    memcpy(again.arg, started.arg, sizeof arg);
    memcpy(next.arg, again.arg, sizeof arg);
    memcpy(&back, next.arg, sizeof back);
    CHECK_EQ_I64(test, memcmp(&arg, &back, sizeof arg), 0);
    CHECK_EQ_U64(test, back.wallet, UINT64_MAX);
    CHECK_EQ_I64(test, back.from_utc, INT64_MIN);
}

static void t_a_done_survives_a_round_trip_through_each_record(ctest_t *test) {
    viva_done done = {.newest_utc = INT64_MAX, .rows = 500, .put = 480, .skipped = 20, .answer = VIVA_ANSWER_END,
                      .flags = VIVA_DONE_MARKED | VIVA_DONE_LIST_COMPLETE};
    viva_ended ended = {0};
    viva_parse_next next = {0};
    viva_done back = {0};
    memcpy(ended.done, &done, sizeof done);
    memcpy(next.done, ended.done, sizeof done);
    memcpy(&back, next.done, sizeof back);
    CHECK_EQ_I64(test, memcmp(&done, &back, sizeof done), 0);
    CHECK_EQ_U64(test, back.rows, 500);
    CHECK_EQ_I64(test, back.newest_utc, INT64_MAX);
}

static void t_operation_and_answer_numbers_are_the_old_ones(ctest_t *test) {
    CHECK_EQ_U64(test, VIVA_OP_NONE, 0);
    CHECK_EQ_U64(test, VIVA_OP_SALES, 1);
    CHECK_EQ_U64(test, VIVA_OP_WALLETS, 2);
    CHECK_EQ_U64(test, VIVA_OP_BENEFICIARIES, 3);
    CHECK_EQ_U64(test, VIVA_OP_ACCOUNT_TXNS, 4);
    CHECK_EQ_U64(test, VIVA_ANSWER_NONE, 0);
    CHECK_EQ_U64(test, VIVA_ANSWER_DATA, 1);
    CHECK_EQ_U64(test, VIVA_ANSWER_TOKEN, 2);
    CHECK_EQ_U64(test, VIVA_ANSWER_END, 3);
    CHECK_EQ_U64(test, VIVA_ANSWER_API_ERROR, 4);
    CHECK_EQ_U64(test, VIVA_ANSWER_TOKEN_REFUSED, 5);
    CHECK_EQ_U64(test, VIVA_ANSWER_HTTP_ERROR, 6);
    CHECK_EQ_U64(test, VIVA_ANSWER_MALFORMED, 7);
}

static void t_a_token_result_is_48_bytes_with_expires_in_first(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(viva_done_token), 48);
    CHECK_EQ_U64(test, offsetof(viva_done_token, expires_in_s), 0);
    CHECK_EQ_U64(test, offsetof(viva_done_token, answer), offsetof(viva_done, answer));
}

static void t_a_token_result_carries_no_token_text(ctest_t *test) {
    viva_done_token done = {.expires_in_s = 3600, .answer = VIVA_ANSWER_TOKEN};
    viva_ended ended = {0};
    viva_done_token back = {0};
    memcpy(ended.done, &done, sizeof done);
    memcpy(&back, ended.done, sizeof back);
    CHECK_EQ_U64(test, back.expires_in_s, 3600);
    CHECK(test, viva_done_token_valid(&back));
}

static void t_the_token_call_is_the_one_added_operation(ctest_t *test) {
    CHECK_EQ_U64(test, VIVA_OP_TOKEN, 5);
    CHECK_EQ_U64(test, VIVA_OP_TOKEN, VIVA_OP_ACCOUNT_TXNS + 1);
}

static void t_flag_and_note_bits_are_the_old_ones(ctest_t *test) {
    CHECK_EQ_U64(test, VIVA_ARG_LAST_WINDOW, 1);
    CHECK_EQ_U64(test, VIVA_ARG_FIRST_WINDOW, 2);
    CHECK_EQ_U64(test, VIVA_DONE_MARKED, 1);
    CHECK_EQ_U64(test, VIVA_DONE_STARTED_FROM_CONFIG, 2);
    CHECK_EQ_U64(test, VIVA_DONE_LIST_COMPLETE, 4);
    CHECK_EQ_U64(test, VIVA_NOTE_NONE, 0);
    CHECK_EQ_U64(test, VIVA_NOTE_NOT_CONFIGURED, 1);
    CHECK_EQ_U64(test, VIVA_NOTE_ACCOUNT_OFF, 2);
    CHECK_EQ_U64(test, VIVA_NOTE_GIVEN_UP, 3);
}

static void t_a_walk_cannot_pass_the_largest_answer(ctest_t *test) {
    CHECK_EQ_U64(test, VIVA_WALK_BYTES_MAX, OUTCALL_ANSWER_MAX);
    CHECK_EQ_U64(test, VIVA_WALK_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, VIVA_HASH_BYTES, OUTCALL_HASH_BYTES);
}

static void t_the_failing_notification_is_the_old_kind(ctest_t *test) {
    CHECK_EQ_U64(test, VIVA_NOTIFY_ADAPTER_FAILING, 0x0d01);
    CHECK_EQ_U64(test, VIVA_SUBJECT_BYTES, 16);
    CHECK_EQ_U64(test, sizeof(viva_raise_refused), 24);
}

static viva_ended refused_search(void) {
    viva_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.operation = VIVA_OP_ACCOUNT_TXNS;
    ended.outcome = OUTCALL_OUTCOME_REFUSED;
    return ended;
}

static void t_a_search_refused_before_any_exchange_misses_its_token(ctest_t *test) {
    viva_ended ended = refused_search();
    CHECK(test, viva_ended_token_missing(&ended));
    ended.outcome = OUTCALL_OUTCOME_NOT_CONFIGURED;
    CHECK(test, viva_ended_token_missing(&ended));
    CHECK(test, !viva_ended_token_missing(NULL));
}

static void t_any_other_end_does_not_miss_a_token(ctest_t *test) {
    viva_ended ended = refused_search();
    ended.http_status = 403;
    CHECK(test, !viva_ended_token_missing(&ended));
    ended = refused_search();
    ended.done[VIVA_DONE_BYTES - 1] = 1;
    CHECK(test, !viva_ended_token_missing(&ended));
    ended = refused_search();
    ended.note = VIVA_NOTE_GIVEN_UP;
    CHECK(test, !viva_ended_token_missing(&ended));
    ended = refused_search();
    ended.operation = VIVA_OP_TOKEN;
    CHECK(test, !viva_ended_token_missing(&ended));
    ended = refused_search();
    ended.outcome = OUTCALL_OUTCOME_UNREACHABLE;
    CHECK(test, !viva_ended_token_missing(&ended));
}

CTEST_SUITE("viva_types",
            {"the_argument_is_56_bytes_as_in_the_want_and_the_go", t_the_argument_is_56_bytes_as_in_the_want_and_the_go},
            {"the_done_is_48_bytes_as_in_the_result_and_the_done", t_the_done_is_48_bytes_as_in_the_result_and_the_done},
            {"the_argument_keeps_its_old_offsets", t_the_argument_keeps_its_old_offsets},
            {"the_done_keeps_its_old_offsets", t_the_done_keeps_its_old_offsets},
            {"a_window_survives_a_round_trip_through_each_record", t_a_window_survives_a_round_trip_through_each_record},
            {"a_done_survives_a_round_trip_through_each_record", t_a_done_survives_a_round_trip_through_each_record},
            {"operation_and_answer_numbers_are_the_old_ones", t_operation_and_answer_numbers_are_the_old_ones},
            {"a_token_result_is_48_bytes_with_expires_in_first", t_a_token_result_is_48_bytes_with_expires_in_first},
            {"a_token_result_carries_no_token_text", t_a_token_result_carries_no_token_text},
            {"the_token_call_is_the_one_added_operation", t_the_token_call_is_the_one_added_operation},
            {"flag_and_note_bits_are_the_old_ones", t_flag_and_note_bits_are_the_old_ones},
            {"a_walk_cannot_pass_the_largest_answer", t_a_walk_cannot_pass_the_largest_answer},
            {"the_failing_notification_is_the_old_kind", t_the_failing_notification_is_the_old_kind},
            {"a_search_refused_before_any_exchange_misses_its_token",
             t_a_search_refused_before_any_exchange_misses_its_token},
            {"any_other_end_does_not_miss_a_token", t_any_other_end_does_not_miss_a_token})
