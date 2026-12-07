#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/src/evtest_internal.h"
#include "lib/rt/evtest/tests/fixture.h"

static evtest bench;
static evtest unopened;

static void t_outputs_keep_their_order(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    counts_added added;
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 10), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 3);
    for (uint32_t index = 0; index < 3; index++) {
        CHECK(test, evtest_output(&bench, index, &head, &payload));
        if (payload == NULL) return;
        memcpy(&added, payload, sizeof added);
        CHECK_EQ_U64(test, head.kind, COUNTS_ADDED);
        CHECK_EQ_U64(test, added.counter, 1 + index);
        CHECK_EQ_I64(test, added.total, 10 + index);
    }
}

static void t_outputs_are_numbered_after_the_event_and_caused_by_it(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 0), EVTEST_OK);
    for (uint32_t index = 0; index < 3; index++) {
        CHECK(test, evtest_output(&bench, index, &head, &payload));
        CHECK_EQ_U64(test, head.seq, 2 + index);
        CHECK_EQ_U64(test, head.cause, 1);
        CHECK_EQ_I64(test, head.time_us, 2000);
        CHECK_EQ_U64(test, head.reserved, 0);
    }
}

static void t_an_unknown_time_reaches_the_outputs(ctest_t *test) {
    counts_poke poke = {.act = POKE_THREE, .arg = 0, .reserved = 0};
    evtest_event event = {.kind = COUNTS_POKE, .len = sizeof poke, .payload = &poke, .time_us = INT64_MIN};
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, evtest_deliver(&bench, &event), EVTEST_OK);
    CHECK(test, evtest_output(&bench, 2, &head, &payload));
    CHECK_EQ_I64(test, head.time_us, INT64_MIN);
}

static void t_next_seq_follows_events_and_outputs(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 1);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 5);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_NONE, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 6);
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 7);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 0), EVTEST_OK);
    CHECK(test, evtest_output(&bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.seq, 8);
    CHECK_EQ_U64(test, head.cause, 7);
}

static void t_outputs_are_replaced_by_each_deliver(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 3);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_SCRATCH, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_NONE, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
}

static void t_dropped_outputs_have_their_bytes_zeroed(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 7), EVTEST_OK);
    CHECK_EQ_U64(test, bench.output_bytes, 3 * (EV_RECORD_EVENT_OVERHEAD + sizeof(counts_added)));
    CHECK(test, !fixture_area_zero_from(&bench, 0));
    CHECK(test, fixture_area_zero_from(&bench, bench.output_bytes));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_SCRATCH, 0), EVTEST_OK);
    CHECK(test, fixture_area_zero_from(&bench, bench.output_bytes));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_NONE, 0), EVTEST_OK);
    CHECK(test, fixture_area_zero_from(&bench, 0));
}

static void t_scratch_is_zero_at_each_call_and_sized_by_the_module(ctest_t *test) {
    counts_added expected = {.ticket = 1, .counter = 1, .total = 4};
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_SCRATCH, 3), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_SCRATCH, 3), EVTEST_OK);
    CHECK(test, evtest_output(&bench, 0, &head, &payload));
    if (payload != NULL) CHECK_EQ_MEM(test, payload, head.len, &expected, sizeof expected);
}

static void t_output_past_the_count_is_false_and_clears_the_answers(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = (const unsigned char *)&head;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK(test, !evtest_output(&bench, 0, &head, &payload));
    CHECK(test, payload == NULL);
    CHECK_EQ_U64(test, head.kind, 0);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_OK);
    CHECK(test, evtest_output(&bench, 0, &head, &payload));
    CHECK(test, !evtest_output(&bench, 1, &head, &payload));
    CHECK(test, !evtest_output(&bench, UINT32_MAX, &head, &payload));
}

static void t_output_accepts_missing_answer_pointers(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_OK);
    CHECK(test, evtest_output(&bench, 0, NULL, &payload));
    CHECK(test, payload != NULL);
    CHECK(test, evtest_output(&bench, 0, &head, NULL));
    CHECK(test, evtest_output(&bench, 0, NULL, NULL));
}

static void t_output_payload_lies_in_the_area_after_the_record_frame(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_OK);
    CHECK(test, evtest_output(&bench, 0, &head, &payload));
    CHECK(test, payload == bench.config.area + EV_RECORD_EVENT_OVERHEAD);
    CHECK_EQ_U64(test, head.len, sizeof(counts_added));
}

static void t_a_payload_inside_the_area_is_an_argument_error(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    evtest_event event;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_OK);
    CHECK(test, evtest_output(&bench, 0, &head, &payload));
    event = (evtest_event){.kind = COUNTS_ADDED, .len = sizeof(counts_added), .payload = payload};
    CHECK_EQ_I64(test, evtest_deliver(&bench, &event), EVTEST_NOT_HANDLED);
    event = (evtest_event){.kind = COUNTS_ADD, .len = sizeof(counts_add), .payload = payload};
    CHECK_EQ_I64(test, evtest_deliver(&bench, &event), EVTEST_ARG);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
}

static void t_outputs_are_parsed_again_and_hold(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 7), EVTEST_OK);
    CHECK(test, evtest_outputs_hold(&bench));
    CHECK(test, !evtest_outputs_hold(&unopened));
}

static void t_a_changed_byte_fails_the_parse_of_outputs(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 7), EVTEST_OK);
    bench.config.area[EV_RECORD_EVENT_OVERHEAD + 8] ^= 0x01;
    CHECK(test, !evtest_outputs_hold(&bench));
}

static void t_a_resealed_value_out_of_range_fails_the_parse_of_outputs(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 7), EVTEST_OK);
    bench.config.area[EV_RECORD_EVENT_OVERHEAD + 4] = 0xFF;
    CHECK(test, rawfile_seal(bench.config.area, bench.output_bytes));
    CHECK(test, !evtest_outputs_hold(&bench));
}

static void t_output_failure_is_a_runtime_defect_and_drops_the_outputs(ctest_t *test) {
    evstep_result result = {.next_seq = 5, .start = 0, .records = 3};
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 7), EVTEST_OK);
    result.bytes = bench.output_bytes;
    bench.config.area[EV_RECORD_EVENT_OVERHEAD + 8] ^= 0x01;
    CHECK_EQ_I64(test, evtest_finish(&bench, EVSTEP_DONE, &result), EVTEST_OUTPUT);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
    CHECK(test, fixture_area_zero_from(&bench, 0));
}

static void t_a_count_that_does_not_match_the_bytes_fails_the_parse(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 7), EVTEST_OK);
    bench.outputs = 2;
    CHECK(test, !evtest_outputs_hold(&bench));
    bench.outputs = 4;
    CHECK(test, !evtest_outputs_hold(&bench));
}

static void t_finish_maps_engine_results(ctest_t *test) {
    evstep_result result = {.next_seq = 9, .reason = EV_REFUSED_SEAL_BROKEN};
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, evtest_finish(&bench, EVSTEP_REFUSED, &result), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_SEAL_BROKEN);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 9);
    CHECK_EQ_I64(test, evtest_finish(&bench, EVSTEP_ARG, &result), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_finish(&bench, EVSTEP_NOT_INPUT, &result), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_finish(&bench, EVSTEP_INVALID, &result), EVTEST_INVALID);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 9);
}

CTEST_SUITE("outputs",
            {"outputs_keep_their_order", t_outputs_keep_their_order},
            {"outputs_are_numbered_after_the_event_and_caused_by_it",
             t_outputs_are_numbered_after_the_event_and_caused_by_it},
            {"an_unknown_time_reaches_the_outputs", t_an_unknown_time_reaches_the_outputs},
            {"next_seq_follows_events_and_outputs", t_next_seq_follows_events_and_outputs},
            {"outputs_are_replaced_by_each_deliver", t_outputs_are_replaced_by_each_deliver},
            {"dropped_outputs_have_their_bytes_zeroed", t_dropped_outputs_have_their_bytes_zeroed},
            {"scratch_is_zero_at_each_call_and_sized_by_the_module",
             t_scratch_is_zero_at_each_call_and_sized_by_the_module},
            {"output_past_the_count_is_false_and_clears_the_answers",
             t_output_past_the_count_is_false_and_clears_the_answers},
            {"output_accepts_missing_answer_pointers", t_output_accepts_missing_answer_pointers},
            {"output_payload_lies_in_the_area_after_the_record_frame",
             t_output_payload_lies_in_the_area_after_the_record_frame},
            {"a_payload_inside_the_area_is_an_argument_error", t_a_payload_inside_the_area_is_an_argument_error},
            {"outputs_are_parsed_again_and_hold", t_outputs_are_parsed_again_and_hold},
            {"a_changed_byte_fails_the_parse_of_outputs", t_a_changed_byte_fails_the_parse_of_outputs},
            {"a_resealed_value_out_of_range_fails_the_parse_of_outputs",
             t_a_resealed_value_out_of_range_fails_the_parse_of_outputs},
            {"output_failure_is_a_runtime_defect_and_drops_the_outputs",
             t_output_failure_is_a_runtime_defect_and_drops_the_outputs},
            {"a_count_that_does_not_match_the_bytes_fails_the_parse",
             t_a_count_that_does_not_match_the_bytes_fails_the_parse},
            {"finish_maps_engine_results", t_finish_maps_engine_results})
