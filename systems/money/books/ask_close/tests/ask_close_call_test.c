#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_close/tests/ask_close_bench.h"

static const char close_failure[] = "the month-end tools are not available.";
static const char close_args[] = "{\"month\":\"2026-11\"}";

static ask_bench_book captured;

static ask_bench_scene scene_of(const char *arguments, uint8_t reads) {
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                             .scratch_bytes = sizeof(ask_close_scratch), .time_us = ASK_BENCH_TIME_US,
                             .reads = reads};
    return scene;
}

static bool dropped(call_request call) {
    ask_bench_scene scene = scene_of(close_args, ASK_BENCH_READS);
    ask_close_ask_bench_direct(&scene, &call, &captured);
    return captured.reserves == 0u && captured.commits == 0u;
}

static bool closed_with(uint16_t tool, const ask_bench_scene *scene) {
    call_request call = ask_close_ask_bench_call(tool, scene->tail_bytes);
    ask_close_ask_bench_direct(scene, &call, &captured);
    return ask_close_ask_bench_closed_directly(&captured, &call, BOOKS_OUTCOME_BROKEN, close_failure);
}

static void t_a_ticket_out_of_range_is_dropped(ctest_t *test) {
    call_request call = ask_close_ask_bench_call(ASK_CLOSE_CLOSE, sizeof close_args - 1u);
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, !dropped(call) && captured.reserved_kind == BOOKS_MONTHEND_CLOSE);
    call.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK(test, dropped(call));
    call = ask_close_ask_bench_call(ASK_CLOSE_CLOSE, sizeof close_args - 1u);
    call.ticket.reserved = 1;
    CHECK(test, dropped(call));
    call.ticket.reserved = 0;
    call.ticket.caller = CALL_CALLER_PERSON - 1u;
    CHECK(test, dropped(call));
    call.ticket.caller = CALL_CALLER_LOGGED + 1u;
    CHECK(test, dropped(call));
}

static void t_an_address_or_size_out_of_range_is_dropped(ctest_t *test) {
    call_request call = ask_close_ask_bench_call(ASK_CLOSE_CLOSE, sizeof close_args - 1u);
    CHECK(test, ask_close_ask_bench_seeded());
    call.address.system = 0;
    CHECK(test, dropped(call));
    call.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, dropped(call));
    call.address.system = ASK_BENCH_SYSTEM;
    call.address.slot = 0;
    CHECK(test, dropped(call));
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, dropped(call));
    call.address.slot = ASK_BENCH_SLOT;
    call.args_bytes = CALL_ARGS_MAX + 1u;
    CHECK(test, dropped(call));
}

static void t_tools_of_the_other_groups_are_left_alone(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    for (uint16_t tool = 0; tool < ASK_CLOSE_FIRST_TOOL; tool++) {
        CHECK(test, ask_close_ask_bench_ask(tool, "{}") == EVTEST_OK && ask_close_ask_bench_outputs() == 0u);
    }
    for (uint16_t tool = ASK_CLOSE_LAST_TOOL + 1u; tool <= BOOKS_TOOLS + 1u; tool++) {
        CHECK(test, ask_close_ask_bench_ask(tool, "{}") == EVTEST_OK && ask_close_ask_bench_outputs() == 0u);
    }
    CHECK(test, ask_close_ask_bench_ask(CALL_TOOL_MAX, "{}") == EVTEST_OK && ask_close_ask_bench_outputs() == 0u);
}

static void t_a_tail_unlike_the_arguments_is_broken(ctest_t *test) {
    ask_bench_scene scene = scene_of(close_args, ASK_BENCH_READS);
    call_request call = ask_close_ask_bench_call(ASK_CLOSE_CLOSE, scene.tail_bytes + 1u);
    CHECK(test, ask_close_ask_bench_seeded());
    ask_close_ask_bench_direct(&scene, &call, &captured);
    CHECK(test, ask_close_ask_bench_closed_directly(&captured, &call, BOOKS_OUTCOME_BROKEN, close_failure));
    call.args_bytes = scene.tail_bytes - 1u;
    ask_close_ask_bench_direct(&scene, &call, &captured);
    CHECK(test, ask_close_ask_bench_closed_directly(&captured, &call, BOOKS_OUTCOME_BROKEN, close_failure));
}

static void t_a_missing_or_short_scratch_is_broken(ctest_t *test) {
    ask_bench_scene scene = scene_of(close_args, ASK_BENCH_READS);
    CHECK(test, ask_close_ask_bench_seeded());
    scene.scratch_bytes = 0;
    CHECK(test, closed_with(ASK_CLOSE_CLOSE, &scene));
    scene.scratch_bytes = sizeof(ask_close_scratch) - 1u;
    CHECK(test, closed_with(ASK_CLOSE_REPORT, &scene));
}

static void t_a_missing_month_end_store_is_not_available_to_every_tool(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    for (uint8_t reads = 0; reads < ASK_BENCH_READS; reads++) {
        ask_bench_scene scene = scene_of("{\"bogus\":1}", reads);
        for (uint16_t tool = ASK_CLOSE_FIRST_TOOL; tool <= ASK_CLOSE_LAST_TOOL; tool++) {
            CHECK(test, closed_with(tool, &scene));
        }
    }
}

static void t_a_missing_read_is_checked_before_the_arguments(ctest_t *test) {
    ask_bench_scene scene = scene_of("[1]", 0);
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, closed_with(ASK_CLOSE_STATUS, &scene));
    scene = scene_of("{\"month\":\"2026-13\"}", 2);
    CHECK(test, closed_with(ASK_CLOSE_STATUS, &scene));
    scene = scene_of("{\"month\":\"2026-13\"}", ASK_BENCH_READS);
    call_request call = ask_close_ask_bench_call(ASK_CLOSE_STATUS, scene.tail_bytes);
    ask_close_ask_bench_direct(&scene, &call, &captured);
    CHECK(test, ask_close_ask_bench_closed_directly(&captured, &call, BOOKS_OUTCOME_BAD_ARGUMENTS,
                                          "month: give a month as YYYY-MM."));
}

static bool reads_month(int64_t time_us, uint16_t tool, int32_t month_day) {
    ask_bench_scene scene = scene_of("{}", ASK_BENCH_READS);
    call_request call = ask_close_ask_bench_call(tool, scene.tail_bytes);
    books_answered sent;
    scene.time_us = time_us;
    ask_close_ask_bench_direct(&scene, &call, &captured);
    if (captured.commits != 1u || captured.reserved_kind != ask_bench_answer_kind(tool)) return false;
    memcpy(&sent, captured.bytes, sizeof sent);
    return sent.outcome == BOOKS_OUTCOME_READ && sent.month_day == month_day && sent.month_given == 0u;
}

static void t_an_unknown_time_reads_the_first_month(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, reads_month(INT64_MIN, ASK_CLOSE_STATUS, BOOKS_DAY_MIN));
    CHECK(test, reads_month(INT64_MIN, ASK_CLOSE_DEVICES, BOOKS_DAY_MIN));
    CHECK(test, reads_month(-1, ASK_CLOSE_FISCAL, BOOKS_DAY_MIN));
    CHECK(test, reads_month(949363200000000, ASK_CLOSE_STATUS, BOOKS_DAY_MIN));
    CHECK(test, reads_month(951868800000000, ASK_CLOSE_STATUS, 10988));
    CHECK(test, reads_month(INT64_MAX, ASK_CLOSE_STATUS, BOOKS_DAY_MAX - 60));
    CHECK(test, reads_month(INT64_MAX, ASK_CLOSE_DEVICES, BOOKS_DAY_MAX - 30));
    CHECK(test, reads_month(ASK_BENCH_TIME_US, ASK_CLOSE_PNL, ASK_BENCH_NOVEMBER));
}

static void t_a_month_after_today_has_not_started(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    ask_bench_time(INT64_MIN);
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_CLOSE, "{\"month\":\"2000-02\"}", "month: give a month that has started."));
    ask_bench_time(INT64_MAX);
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_STATUS, "{\"month\":\"2100-01\"}", "month: give a month as YYYY-MM."));
    books_answered answered = ask_bench_read_of(47451, 1);
    CHECK(test, ask_bench_answers(ASK_CLOSE_STATUS, "{\"month\":\"2099-12\"}", &answered, NULL));
}

CTEST_SUITE("ask_close_call", {"a_ticket_out_of_range_is_dropped", t_a_ticket_out_of_range_is_dropped},
            {"an_address_or_size_out_of_range_is_dropped", t_an_address_or_size_out_of_range_is_dropped},
            {"tools_of_the_other_groups_are_left_alone", t_tools_of_the_other_groups_are_left_alone},
            {"a_tail_unlike_the_arguments_is_broken", t_a_tail_unlike_the_arguments_is_broken},
            {"a_missing_or_short_scratch_is_broken", t_a_missing_or_short_scratch_is_broken},
            {"a_missing_month_end_store_is_not_available_to_every_tool",
             t_a_missing_month_end_store_is_not_available_to_every_tool},
            {"a_missing_read_is_checked_before_the_arguments", t_a_missing_read_is_checked_before_the_arguments},
            {"an_unknown_time_reads_the_first_month", t_an_unknown_time_reads_the_first_month},
            {"a_month_after_today_has_not_started", t_a_month_after_today_has_not_started})
