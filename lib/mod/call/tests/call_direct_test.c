#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

enum { ASKED_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1 };

typedef call_bench_scene direct_scene;

static call_bench_book book;
static unsigned char tail_bytes_store[CALL_ARGS_MAX + 16];

static void run_direct(const direct_scene *scene, uint16_t number, const call_request *request) {
    call_bench_run_direct(scene, number, request, &book);
}

static direct_scene scene_for(uint64_t starts, uint32_t tail_bytes) {
    direct_scene scene = {.system = 4, .scope = 2, .own_starts = starts, .tail = tail_bytes_store,
                          .tail_bytes = tail_bytes, .starts_part = true};
    memset(&book, 0, sizeof book);
    call_bench_fill(tail_bytes_store, sizeof tail_bytes_store, 1);
    return scene;
}

static void t_a_matching_tail_is_copied_after_the_fixed_part(ctest_t *test) {
    direct_scene scene = scene_for(8, 5);
    call_request request = call_bench_envelope(4, 2, 8);
    request.args_bytes = 5;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 1);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_kind, ASKED_SLOT);
    CHECK_EQ_U64(test, book.reserved_bytes, CALL_REQUEST_BYTES + 5);
    CHECK_EQ_MEM(test, book.bytes, CALL_REQUEST_BYTES, &request, CALL_REQUEST_BYTES);
    CHECK_EQ_MEM(test, book.bytes + CALL_REQUEST_BYTES, 5, tail_bytes_store, 5);
}

static void t_a_stated_length_below_the_tail_emits_nothing(ctest_t *test) {
    direct_scene scene = scene_for(8, 5);
    call_request request = call_bench_envelope(4, 2, 8);
    request.args_bytes = 4;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
    CHECK_EQ_U64(test, book.commits, 0);
}

static void t_a_stated_length_above_the_tail_emits_nothing(ctest_t *test) {
    direct_scene scene = scene_for(8, 5);
    call_request request = call_bench_envelope(4, 2, 8);
    request.args_bytes = 6;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
}

static void t_a_stated_length_past_the_range_emits_nothing_even_when_the_tail_agrees(ctest_t *test) {
    direct_scene scene = scene_for(8, CALL_ARGS_MAX + 1);
    call_request request = call_bench_envelope(4, 2, 8);
    request.args_bytes = CALL_ARGS_MAX + 1;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
    scene = scene_for(8, CALL_ARGS_MAX);
    request.args_bytes = CALL_ARGS_MAX;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.commits, 1);
}

static void t_the_largest_stated_length_never_reaches_a_copy(ctest_t *test) {
    direct_scene scene = scene_for(8, UINT32_MAX);
    call_request request = call_bench_envelope(4, 2, 8);
    request.args_bytes = UINT32_MAX;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
    scene.tail_bytes = 0;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
}

static void t_an_empty_tail_with_no_pointer_is_the_fixed_part_alone(ctest_t *test) {
    direct_scene scene = scene_for(8, 0);
    call_request request = call_bench_envelope(4, 2, 8);
    scene.tail = NULL;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_bytes, CALL_REQUEST_BYTES);
}

static void t_a_stated_tail_with_no_pointer_emits_nothing(ctest_t *test) {
    direct_scene scene = scene_for(8, 4);
    call_request request = call_bench_envelope(4, 2, 8);
    request.args_bytes = 4;
    scene.tail = NULL;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
}

static void t_a_view_without_the_right_starts_part_emits_nothing(ctest_t *test) {
    direct_scene scene = scene_for(8, 0);
    call_request request = call_bench_envelope(4, 2, 8);
    scene.starts_part = false;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
}

static void t_a_refused_reserve_commits_nothing(ctest_t *test) {
    direct_scene scene = scene_for(8, 3);
    call_request request = call_bench_envelope(4, 2, 8);
    request.args_bytes = 3;
    book.refuse = true;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 1);
    CHECK_EQ_U64(test, book.commits, 0);
}

static void t_a_view_base_that_is_not_a_scope_multiple_takes_nothing(ctest_t *test) {
    direct_scene scene = scene_for(8, 0);
    call_request request = call_bench_envelope(4, 2, 8);
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.commits, 1);
    scene = scene_for(8, 0);
    scene.base_shift = 1;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
}

static void t_a_system_scope_view_with_base_zero_takes_no_envelope(ctest_t *test) {
    direct_scene scene = scene_for(8, 0);
    call_request request = call_bench_envelope(4, 0, 8);
    scene.scope = 0;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
}

static void t_a_ticket_past_its_ranges_emits_nothing(ctest_t *test) {
    direct_scene scene = scene_for(8, 0);
    call_request request = call_bench_envelope(4, 2, 8);
    request.ticket.tool = CALL_TOOL_MAX + 1;
    run_direct(&scene, 4, &request);
    request.ticket.tool = CALL_TOOL_MAX;
    request.ticket.caller = 0;
    run_direct(&scene, 4, &request);
    request.ticket.caller = CALL_CALLER_LOGGED + 1;
    run_direct(&scene, 4, &request);
    request.ticket.caller = CALL_CALLER_LOGGED;
    request.ticket.reserved = 1;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.reserves, 0);
    request.ticket.reserved = 0;
    run_direct(&scene, 4, &request);
    CHECK_EQ_U64(test, book.commits, 1);
}

CTEST_SUITE("call_direct",
            {"a_matching_tail_is_copied_after_the_fixed_part", t_a_matching_tail_is_copied_after_the_fixed_part},
            {"a_stated_length_below_the_tail_emits_nothing", t_a_stated_length_below_the_tail_emits_nothing},
            {"a_stated_length_above_the_tail_emits_nothing", t_a_stated_length_above_the_tail_emits_nothing},
            {"a_stated_length_past_the_range_emits_nothing_when_tail_agrees",
             t_a_stated_length_past_the_range_emits_nothing_even_when_the_tail_agrees},
            {"the_largest_stated_length_never_reaches_a_copy", t_the_largest_stated_length_never_reaches_a_copy},
            {"an_empty_tail_with_no_pointer_is_the_fixed_part_alone",
             t_an_empty_tail_with_no_pointer_is_the_fixed_part_alone},
            {"a_stated_tail_with_no_pointer_emits_nothing", t_a_stated_tail_with_no_pointer_emits_nothing},
            {"a_view_without_the_right_starts_part_emits_nothing", t_a_view_without_the_right_starts_part_emits_nothing},
            {"a_refused_reserve_commits_nothing", t_a_refused_reserve_commits_nothing},
            {"a_view_base_that_is_not_a_scope_multiple_takes_nothing",
             t_a_view_base_that_is_not_a_scope_multiple_takes_nothing},
            {"a_ticket_past_its_ranges_emits_nothing", t_a_ticket_past_its_ranges_emits_nothing},
            {"a_system_scope_view_with_base_zero_takes_no_envelope", t_a_system_scope_view_with_base_zero_takes_no_envelope})
