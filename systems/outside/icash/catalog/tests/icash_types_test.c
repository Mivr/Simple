#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/catalog/icash_catalog.h"

static void t_args_are_56_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(icash_arg), 56);
    CHECK_EQ_U64(test, sizeof(icash_arg), OUTCALL_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_want *)0)->arg), sizeof(icash_arg));
    CHECK_EQ_U64(test, sizeof(((outcall_go *)0)->arg), sizeof(icash_arg));
}

static void t_done_is_48_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(icash_done), 48);
    CHECK_EQ_U64(test, sizeof(icash_done), OUTCALL_DONE_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_done *)0)->done_arg), sizeof(icash_done));
    CHECK_EQ_U64(test, sizeof(((outcall_result *)0)->done_arg), sizeof(icash_done));
}

static void t_an_arg_survives_a_round_trip_through_each_record(ctest_t *test) {
    icash_arg arg = {.now_utc = INT64_MIN, .from_utc = INT64_MAX, .mark_utc = -1, .offset = UINT32_MAX, .group = 9};
    icash_started started = {0};
    icash_pull_again again = {0};
    icash_parse_next next = {0};
    icash_arg back = {0};
    memcpy(started.arg, &arg, sizeof arg);
    memcpy(again.arg, started.arg, sizeof arg);
    memcpy(next.arg, again.arg, sizeof arg);
    memcpy(&back, next.arg, sizeof back);
    CHECK_EQ_I64(test, memcmp(&arg, &back, sizeof arg), 0);
    CHECK_EQ_I64(test, back.now_utc, INT64_MIN);
    CHECK_EQ_U64(test, back.group, 9);
}

static void t_a_done_survives_a_round_trip_through_each_record(ctest_t *test) {
    icash_done done = {.newest_utc = INT64_MAX, .rows = 100, .total = UINT32_MAX, .answer = ICASH_ANSWER_HTTP_ERROR};
    icash_ended ended = {0};
    icash_parse_next next = {0};
    icash_done back = {0};
    memcpy(ended.done, &done, sizeof done);
    memcpy(next.done, ended.done, sizeof done);
    memcpy(&back, next.done, sizeof back);
    CHECK_EQ_I64(test, memcmp(&done, &back, sizeof done), 0);
    CHECK_EQ_U64(test, back.answer, 11);
}

static void t_operation_numbers_are_the_old_ones(ctest_t *test) {
    CHECK_EQ_U64(test, ICASH_OP_ITEMS, 1);
    CHECK_EQ_U64(test, ICASH_OP_COMPLETED, 2);
    CHECK_EQ_U64(test, ICASH_OP_DELETED, 3);
    CHECK_EQ_U64(test, ICASH_OP_OPEN, 4);
    CHECK_EQ_U64(test, ICASH_OP_RECEIPT, 5);
    CHECK_EQ_U64(test, ICASH_OP_ADD, 6);
    CHECK_EQ_U64(test, ICASH_OP_UPDATE, 7);
    CHECK_EQ_U64(test, ICASH_OP_GROUPS, 8);
    CHECK_EQ_U64(test, ICASH_OP_GROUP_ADD, 9);
    CHECK_EQ_U64(test, ICASH_OP_GROUP_UPDATE, 10);
}

static void t_notes_and_answers_are_the_old_ones(ctest_t *test) {
    CHECK_EQ_U64(test, ICASH_NOTE_NONE, 0);
    CHECK_EQ_U64(test, ICASH_NOTE_STALE, 1);
    CHECK_EQ_U64(test, ICASH_NOTE_NOT_CONFIGURED, 2);
    CHECK_EQ_U64(test, ICASH_NOTE_GIVEN_UP, 3);
    CHECK_EQ_U64(test, ICASH_ANSWER_NONE, 0);
    CHECK_EQ_U64(test, ICASH_ANSWER_DATA, 1);
    CHECK_EQ_U64(test, ICASH_ANSWER_LOGGED_IN, 4);
    CHECK_EQ_U64(test, ICASH_ANSWER_HTTP_ERROR, 11);
}

static void t_flag_bits_are_the_old_ones(ctest_t *test) {
    CHECK_EQ_U64(test, ICASH_ARG_SORT_OFF, 1);
    CHECK_EQ_U64(test, ICASH_ARG_UNSORTED, 2);
    CHECK_EQ_U64(test, ICASH_DONE_END, 1);
    CHECK_EQ_U64(test, ICASH_DONE_UNSORTED, 2);
}

static void t_a_walk_cannot_pass_the_largest_answer(ctest_t *test) {
    CHECK_EQ_U64(test, ICASH_WALK_BYTES_MAX, OUTCALL_ANSWER_MAX);
    CHECK_EQ_U64(test, ICASH_WALK_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, ICASH_HASH_BYTES, OUTCALL_HASH_BYTES);
}

CTEST_SUITE("icash_types",
            {"args_are_56_bytes", t_args_are_56_bytes},
            {"done_is_48_bytes", t_done_is_48_bytes},
            {"an_arg_survives_a_round_trip_through_each_record", t_an_arg_survives_a_round_trip_through_each_record},
            {"a_done_survives_a_round_trip_through_each_record", t_a_done_survives_a_round_trip_through_each_record},
            {"operation_numbers_are_the_old_ones", t_operation_numbers_are_the_old_ones},
            {"notes_and_answers_are_the_old_ones", t_notes_and_answers_are_the_old_ones},
            {"flag_bits_are_the_old_ones", t_flag_bits_are_the_old_ones},
            {"a_walk_cannot_pass_the_largest_answer", t_a_walk_cannot_pass_the_largest_answer})
