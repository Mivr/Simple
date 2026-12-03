#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/catalog/d1_catalog.h"

static void t_every_argument_shape_is_56_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(d1_arg_page), 56);
    CHECK_EQ_U64(test, sizeof(d1_arg_changed), 56);
    CHECK_EQ_U64(test, sizeof(d1_arg_missing), 56);
    CHECK_EQ_U64(test, sizeof(d1_arg_change), 56);
    CHECK_EQ_U64(test, D1_ARG_BYTES, OUTCALL_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_want *)0)->arg), D1_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_go *)0)->arg), D1_ARG_BYTES);
}

static void t_every_done_shape_is_48_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(d1_done_page), 48);
    CHECK_EQ_U64(test, sizeof(d1_done_changed), 48);
    CHECK_EQ_U64(test, sizeof(d1_done_missing), 48);
    CHECK_EQ_U64(test, sizeof(d1_done_change), 48);
    CHECK_EQ_U64(test, D1_DONE_BYTES, OUTCALL_DONE_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_done *)0)->done_arg), D1_DONE_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_result *)0)->done_arg), D1_DONE_BYTES);
}

static void t_the_change_argument_keeps_its_old_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(d1_arg_change, rounds), 4);
    CHECK_EQ_U64(test, offsetof(d1_arg_change, resv), 8);
    CHECK_EQ_U64(test, offsetof(d1_arg_change, table), 24);
    CHECK_EQ_U64(test, offsetof(d1_arg_change, notes_hash), 40);
    CHECK_EQ_U64(test, offsetof(d1_arg_change, arrival_min), 48);
    CHECK_EQ_U64(test, offsetof(d1_arg_change, party), 50);
    CHECK_EQ_U64(test, sizeof(((d1_arg_change *)0)->notes_hash), 8);
}

static void t_a_change_survives_a_round_trip_through_each_record(ctest_t *test) {
    d1_arg_change arg = {.change = UINT32_MAX, .rounds = 5, .notes_hash = UINT64_MAX, .arrival_min = 1439, .party = 12};
    d1_started started = {0};
    d1_pull_again again = {0};
    d1_parse_next next = {0};
    d1_arg_change back = {0};
    memcpy(started.arg, &arg, sizeof arg);
    memcpy(again.arg, started.arg, sizeof arg);
    memcpy(next.arg, again.arg, sizeof arg);
    memcpy(&back, next.arg, sizeof back);
    CHECK_EQ_I64(test, memcmp(&arg, &back, sizeof arg), 0);
    CHECK_EQ_U64(test, back.notes_hash, UINT64_MAX);
    CHECK_EQ_U64(test, back.party, 12);
}

static void t_a_changed_window_survives_a_round_trip(ctest_t *test) {
    d1_arg_changed arg = {.from_ms = INT64_MIN, .page = UINT16_MAX};
    d1_started started = {0};
    d1_arg_changed back = {0};
    memset(arg.from_id, 0xa5, sizeof arg.from_id);
    memcpy(started.arg, &arg, sizeof arg);
    memcpy(&back, started.arg, sizeof back);
    CHECK_EQ_I64(test, memcmp(&arg, &back, sizeof arg), 0);
    CHECK_EQ_I64(test, back.from_ms, INT64_MIN);
}

static void t_a_done_survives_a_round_trip_through_each_record(ctest_t *test) {
    d1_done_changed done = {.verdict = D1_DONE_ROWS, .rows = 25, .skipped = 3, .last_ms = INT64_MAX};
    d1_ended ended = {0};
    d1_parse_next next = {0};
    d1_done_changed back = {0};
    memcpy(ended.done, &done, sizeof done);
    memcpy(next.done, ended.done, sizeof done);
    memcpy(&back, next.done, sizeof back);
    CHECK_EQ_I64(test, memcmp(&done, &back, sizeof done), 0);
    CHECK_EQ_U64(test, back.rows, 25);
    CHECK_EQ_I64(test, back.last_ms, INT64_MAX);
}

static void t_the_verdict_is_the_first_byte_of_every_done_shape(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(d1_done_page, verdict), 0);
    CHECK_EQ_U64(test, offsetof(d1_done_changed, verdict), 0);
    CHECK_EQ_U64(test, offsetof(d1_done_missing, verdict), 0);
    CHECK_EQ_U64(test, offsetof(d1_done_change, verdict), 0);
}

static void t_operation_and_verdict_numbers_are_the_old_ones(ctest_t *test) {
    CHECK_EQ_U64(test, D1_OP_RESV_CHANGED, 1);
    CHECK_EQ_U64(test, D1_OP_RESV_ALL, 2);
    CHECK_EQ_U64(test, D1_OP_RESV_MISSING, 3);
    CHECK_EQ_U64(test, D1_OP_EVENTS, 4);
    CHECK_EQ_U64(test, D1_OP_SERIES, 5);
    CHECK_EQ_U64(test, D1_OP_CHECK, 6);
    CHECK_EQ_U64(test, D1_OP_PUSH, 7);
    CHECK_EQ_U64(test, D1_DONE_NONE, 0);
    CHECK_EQ_U64(test, D1_DONE_ROWS, 1);
    CHECK_EQ_U64(test, D1_DONE_EMPTY_REFUSED, 2);
    CHECK_EQ_U64(test, D1_DONE_APPLIED, 3);
    CHECK_EQ_U64(test, D1_DONE_FAILED, 4);
    CHECK_EQ_U64(test, D1_DONE_NOT_APPLIED, 5);
    CHECK_EQ_U64(test, D1_DONE_UNSURE, 6);
}

static void t_page_flag_bits_are_the_old_ones(ctest_t *test) {
    CHECK_EQ_U64(test, D1_PAGE_GAPS_OK, 1);
    CHECK_EQ_U64(test, D1_PAGE_ISSUED_ANY, 2);
    CHECK_EQ_U64(test, D1_PAGE_EMPTY_OK, 4);
}

static void t_a_walk_cannot_pass_the_largest_answer(ctest_t *test) {
    CHECK_EQ_U64(test, D1_WALK_BYTES_MAX, OUTCALL_ANSWER_MAX);
    CHECK_EQ_U64(test, D1_WALK_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, D1_HASH_BYTES, OUTCALL_HASH_BYTES);
}

CTEST_SUITE("d1_types",
            {"every_argument_shape_is_56_bytes", t_every_argument_shape_is_56_bytes},
            {"every_done_shape_is_48_bytes", t_every_done_shape_is_48_bytes},
            {"the_change_argument_keeps_its_old_offsets", t_the_change_argument_keeps_its_old_offsets},
            {"a_change_survives_a_round_trip_through_each_record", t_a_change_survives_a_round_trip_through_each_record},
            {"a_changed_window_survives_a_round_trip", t_a_changed_window_survives_a_round_trip},
            {"a_done_survives_a_round_trip_through_each_record", t_a_done_survives_a_round_trip_through_each_record},
            {"the_verdict_is_the_first_byte_of_every_done_shape", t_the_verdict_is_the_first_byte_of_every_done_shape},
            {"operation_and_verdict_numbers_are_the_old_ones", t_operation_and_verdict_numbers_are_the_old_ones},
            {"page_flag_bits_are_the_old_ones", t_page_flag_bits_are_the_old_ones},
            {"a_walk_cannot_pass_the_largest_answer", t_a_walk_cannot_pass_the_largest_answer})
