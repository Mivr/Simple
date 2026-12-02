#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

enum { START = 5, SYSTEM = 3, SCOPE = 2, NUMBER = 3, STEP_TIME = 777000 };

static call_request pinned_request(uint32_t args_bytes) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, START);
    request.args_bytes = args_bytes;
    return request;
}

static bool open_place(void) {
    return call_bench_open(NUMBER, SYSTEM, SCOPE) && call_bench_fold_started(START) == EVTEST_OK;
}

static void t_the_envelope_for_this_instance_is_re_emitted_byte_for_byte(ctest_t *test) {
    call_request request = pinned_request(7);
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send(&request, "{\"a\":1}", 7), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, "{\"a\":1}", 7));
}

static void t_the_asked_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {
        0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x04, 0x03, 0x02, 0x01, 0x07, 0x00, 0x01, 0x00,
        0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x02, 0x00, 0x07, 0x00, 0x00, 0x00,
        '{',  '"',  'a',  '"',  ':',  '1',  '}'};
    evtest_expect pinned = {.kind = call_bench_asked_kind(SCOPE), .len = sizeof expected, .payload = expected};
    call_request request = pinned_request(7);
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send(&request, "{\"a\":1}", 7), EVTEST_OK);
    CHECK(test, evtest_only_output(&call_bench_kit()->bench, &pinned));
}

static void t_the_ticket_and_the_starts_are_copied_unchanged(ctest_t *test) {
    call_request request = pinned_request(0);
    CHECK(test, open_place());
    request.ticket = (call_ticket){.conn = UINT64_MAX, .person = UINT32_MAX, .tool = CALL_TOOL_MAX,
                                   .caller = CALL_CALLER_LOGGED, .reserved = 0};
    CHECK_EQ_I64(test, call_bench_send(&request, NULL, 0), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, NULL, 0));
    request.ticket = (call_ticket){.conn = 0, .person = 0, .tool = 0, .caller = CALL_CALLER_PERSON, .reserved = 0};
    CHECK_EQ_I64(test, call_bench_send(&request, NULL, 0), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, NULL, 0));
}

static void t_an_empty_arguments_tail_emits_the_fixed_part_alone(ctest_t *test) {
    call_request request = pinned_request(0);
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send(&request, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&call_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&call_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.len, CALL_REQUEST_BYTES);
}

static void t_tails_of_every_size_are_copied_unchanged(ctest_t *test) {
    static unsigned char tail[CALL_ARGS_MAX];
    static const uint32_t sizes[] = {1, 2, 7, 8, 9, 255, 256, 4095, 4096, 65471, CALL_ARGS_MAX};
    CHECK(test, open_place());
    call_bench_fill(tail, sizeof tail, 3);
    for (size_t index = 0; index < sizeof sizes / sizeof sizes[0]; index++) {
        call_request request = pinned_request(sizes[index]);
        CHECK_EQ_I64(test, call_bench_send(&request, tail, sizes[index]), EVTEST_OK);
        CHECK(test, call_bench_is_asked(&request, tail, sizes[index]));
    }
}

static void t_the_largest_tail_and_one_byte_more(ctest_t *test) {
    static unsigned char tail[CALL_ARGS_MAX + 1];
    call_request request = pinned_request(CALL_ARGS_MAX);
    CHECK(test, open_place());
    call_bench_fill(tail, sizeof tail, 9);
    CHECK_EQ_I64(test, call_bench_send(&request, tail, CALL_ARGS_MAX), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, tail, CALL_ARGS_MAX));
    request.args_bytes = CALL_ARGS_MAX + 1;
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send(&request, tail, CALL_ARGS_MAX + 1), EVTEST_INVALID);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, call_bench_send_stored(&request, tail, CALL_ARGS_MAX + 1), EVTEST_INVALID);
    CHECK(test, call_bench_silent());
}

static void t_a_stated_length_that_disagrees_is_refused(ctest_t *test) {
    call_request request = pinned_request(4);
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send(&request, "abcdef", 6), EVTEST_INVALID);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, call_bench_send_stored(&request, "abcdef", 6), EVTEST_INVALID);
    request.args_bytes = 6;
    CHECK_EQ_I64(test, call_bench_send_stored(&request, "abcd", 4), EVTEST_INVALID);
    CHECK(test, call_bench_silent());
}

static void t_asked_has_the_kind_the_subsystem_catalog_gave_it(ctest_t *test) {
    call_request request = call_bench_envelope(1, 1, START);
    for (uint16_t scope = 1; scope <= CALL_SLOT_MAX; scope++) {
        ev_head head = {0};
        const unsigned char *payload = NULL;
        request.address.slot = scope;
        CHECK(test, call_bench_open(1, 1, scope) && call_bench_fold_started(START) == EVTEST_OK);
        CHECK_EQ_I64(test, call_bench_send(&request, NULL, 0), EVTEST_OK);
        CHECK(test, evtest_output(&call_bench_kit()->bench, 0, &head, &payload));
        CHECK_EQ_U64(test, head.kind, (uint32_t)scope * EV_SCOPE_KINDS);
    }
}

static void t_exactly_one_output_per_unwrapped_envelope(ctest_t *test) {
    call_request request = pinned_request(2);
    CHECK(test, open_place());
    CHECK_EQ_I64(test, call_bench_send(&request, "{}", 2), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&call_bench_kit()->bench), 1);
    CHECK_EQ_I64(test, call_bench_send(&request, "{}", 2), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&call_bench_kit()->bench), 1);
}

static void t_a_routed_envelope_steps_as_a_host_steps_it(ctest_t *test) {
    call_request request = pinned_request(2);
    evtest_event event;
    CHECK(test, call_bench_open_stepping(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, evtest_kit_start(call_bench_kit(), START, STEP_TIME), EVTEST_OK);
    event = call_bench_event(&request, "{}", 2);
    event.stored = true;
    event.time_us = STEP_TIME + 5;
    CHECK_EQ_I64(test, evtest_kit_step(call_bench_kit(), &event), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, "{}", 2));
    CHECK_EQ_U64(test, evtest_refusal(&call_bench_kit()->bench), EV_REFUSED_NONE);
}

CTEST_SUITE("call_unwrap",
            {"the_envelope_for_this_instance_is_re_emitted_byte_for_byte",
             t_the_envelope_for_this_instance_is_re_emitted_byte_for_byte},
            {"the_asked_bytes_are_pinned_exactly", t_the_asked_bytes_are_pinned_exactly},
            {"the_ticket_and_the_starts_are_copied_unchanged", t_the_ticket_and_the_starts_are_copied_unchanged},
            {"an_empty_arguments_tail_emits_the_fixed_part_alone",
             t_an_empty_arguments_tail_emits_the_fixed_part_alone},
            {"tails_of_every_size_are_copied_unchanged", t_tails_of_every_size_are_copied_unchanged},
            {"the_largest_tail_and_one_byte_more", t_the_largest_tail_and_one_byte_more},
            {"a_stated_length_that_disagrees_with_the_record_is_refused",
             t_a_stated_length_that_disagrees_is_refused},
            {"asked_has_the_kind_the_subsystem_catalog_gave_it", t_asked_has_the_kind_the_subsystem_catalog_gave_it},
            {"exactly_one_output_per_unwrapped_envelope", t_exactly_one_output_per_unwrapped_envelope},
            {"a_routed_envelope_steps_as_a_host_steps_it", t_a_routed_envelope_steps_as_a_host_steps_it})
