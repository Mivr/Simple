#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/reply/reply.h"

static void t_the_calls_layout_is_pinned_to_the_readme_table(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(reply_calls), 262224);
    CHECK_EQ_U64(test, offsetof(reply_calls, starts), 0);
    CHECK_EQ_U64(test, offsetof(reply_calls, stash_conn), 8);
    CHECK_EQ_U64(test, offsetof(reply_calls, stash_seq), 16);
    CHECK_EQ_U64(test, offsetof(reply_calls, ignored), 24);
    CHECK_EQ_U64(test, offsetof(reply_calls, damaged), 28);
    CHECK_EQ_U64(test, offsetof(reply_calls, full), 32);
    CHECK_EQ_U64(test, offsetof(reply_calls, reserved), 36);
    CHECK_EQ_U64(test, offsetof(reply_calls, calls), 40);
    CHECK_EQ_U64(test, offsetof(reply_calls, wake_s), 262216);
    CHECK_EQ_U64(test, offsetof(reply_calls, held_timeouts), 262220);
    CHECK_EQ_U64(test, sizeof(((reply_calls *)0)->calls) / sizeof(reply_call), 4);
}

static void t_the_call_layout_is_pinned_to_the_readme_table(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(reply_call), 65544);
    CHECK_EQ_U64(test, sizeof(mcpserve_pending), 40);
    CHECK_EQ_U64(test, offsetof(reply_call, pending), 0);
    CHECK_EQ_U64(test, offsetof(reply_call, opened_seq), 40);
    CHECK_EQ_U64(test, offsetof(reply_call, envelope_seq), 48);
    CHECK_EQ_U64(test, offsetof(reply_call, ask_seq), 56);
    CHECK_EQ_U64(test, offsetof(reply_call, person), 64);
    CHECK_EQ_U64(test, offsetof(reply_call, left_s), 68);
    CHECK_EQ_U64(test, offsetof(reply_call, used), 72);
    CHECK_EQ_U64(test, offsetof(reply_call, fresh), 73);
    CHECK_EQ_U64(test, offsetof(reply_call, refused), 74);
    CHECK_EQ_U64(test, offsetof(reply_call, reserved), 75);
    CHECK_EQ_U64(test, sizeof(((reply_call *)0)->reserved), 5);
    CHECK_EQ_U64(test, offsetof(reply_call, tail), 80);
    CHECK_EQ_U64(test, sizeof(((reply_call *)0)->tail), MCPSERVE_PENDING_TAIL_MAX);
}

static void t_the_scratch_layout_is_pinned_to_the_readme_table(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(reply_scratch), 1697024);
    CHECK_EQ_U64(test, offsetof(reply_scratch, arena), 0);
    CHECK_EQ_U64(test, offsetof(reply_scratch, text), 1048576);
    CHECK_EQ_U64(test, offsetof(reply_scratch, body), 1048576 + 32768);
    CHECK_EQ_U64(test, offsetof(reply_scratch, args), 1048576 + 32768 + 262144);
    CHECK_EQ_U64(test, offsetof(reply_scratch, answer), 1048576 + 32768 + 262144 + 65536);
    CHECK_EQ_U64(test, offsetof(reply_scratch, server), 1048576 + 32768 + 262144 + 65536 + 262400);
    CHECK_EQ_U64(test, sizeof(mcpwrap_server), 25600);
}

static void t_the_module_descriptor_is_as_the_design_has_it(ctest_t *test) {
    CHECK_EQ_STR(test, reply_module.name, "mcpserve.reply");
    CHECK_EQ_U64(test, reply_module.handler_count, 2);
    CHECK_EQ_U64(test, reply_module.read_count, 2);
    CHECK_EQ_U64(test, reply_module.selector_count, 0);
    CHECK_EQ_U64(test, reply_module.state_bytes, 0);
    CHECK_EQ_U64(test, reply_module.scratch_bytes, sizeof(reply_scratch));
    CHECK_EQ_STR(test, reply_module.reads[0].selector, "endpoints.table");
    CHECK_EQ_STR(test, reply_module.reads[1].selector, "mcpserve.calls");
    CHECK_EQ_U64(test, reply_module.reads[1].bytes, sizeof(reply_calls));
}

static void t_http_send_is_declared_for_four_parts_and_four_calls(ctest_t *test) {
    CHECK_EQ_U64(test, reply_module.handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, reply_module.handlers[0].emits[0].most, 4);
    CHECK_EQ_U64(test, reply_module.handlers[1].emit_count, 1);
    CHECK_EQ_U64(test, reply_module.handlers[1].emits[0].most, 4);
    CHECK_EQ_U64(test, REPLY_PART_BYTES, 65480);
}

CTEST_SUITE("reply_layout",
            {"the_calls_layout_is_pinned_to_the_readme_table", t_the_calls_layout_is_pinned_to_the_readme_table},
            {"the_call_layout_is_pinned_to_the_readme_table", t_the_call_layout_is_pinned_to_the_readme_table},
            {"the_scratch_layout_is_pinned_to_the_readme_table", t_the_scratch_layout_is_pinned_to_the_readme_table},
            {"the_module_descriptor_is_as_the_design_has_it", t_the_module_descriptor_is_as_the_design_has_it},
            {"http_send_is_declared_for_four_parts_and_four_calls", t_http_send_is_declared_for_four_parts_and_four_calls})
