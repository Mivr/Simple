#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

static bool seeded(void) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, view_bench_local("2026-12-03", 9, 15), "Unpaid");
    return view_bench_open() && view_bench_raise_one(&raise) == 1;
}

static bool one_reply_for(uint16_t tool, uint8_t outcome, uint8_t reason) {
    static view_bench_run run;
    notify_answered answered = view_bench_marked(outcome, 1, 0);
    call_reply fixed;
    answered.call.ticket.tool = tool;
    answered.reason = reason;
    run.reads = 2;
    if (!view_bench_run_is(&answered, "", 0, &run) || run.reserved_kind != MCP_CALL_REPLY) return false;
    memcpy(&fixed, run.bytes, sizeof fixed);
    if (fixed.conn != VB_CONN || fixed.overflow != 0u || fixed.bytes != run.reserved_bytes - CALL_REPLY_BYTES) return false;
    return evcat_layout(&call_reply_entry, run.bytes, run.reserved_bytes) == EVCAT_VALID;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, seeded());
    for (uint16_t tool = 0; tool <= NOTIFY_VIEW_TOOL_COUNT; tool++) {
        for (uint8_t outcome = 0; outcome <= NOTIFY_OUTCOME_BAD_ARGUMENTS + 1u; outcome++) {
            CHECK(test, one_reply_for(tool, outcome, 0));
        }
    }
}

static void t_every_refusal_reason_gets_one_reply(ctest_t *test) {
    CHECK(test, seeded());
    for (uint32_t reason = 0; reason <= UINT8_MAX; reason++) {
        CHECK(test, one_reply_for(NOTIFY_VIEW_TOOL_MARK_NOTIFICATION_DONE, NOTIFY_OUTCOME_REFUSED, (uint8_t)reason));
    }
}

static void t_changed_and_read_answers_are_not_errors(ctest_t *test) {
    notify_answered changed = view_bench_marked(NOTIFY_OUTCOME_CHANGED, 1, 0);
    notify_answered unchanged = view_bench_marked(NOTIFY_OUTCOME_UNCHANGED, 1, 0);
    notify_answered list = view_bench_open_list(0);
    core_str_t text;
    bool is_error = true;
    CHECK(test, seeded());
    CHECK(test, notify_view_bench_shows(&changed, &text, &is_error) && !is_error);
    CHECK(test, notify_view_bench_shows(&unchanged, &text, &is_error) && !is_error);
    CHECK(test, notify_view_bench_shows(&list, &text, &is_error) && !is_error);
}

static void t_refusals_and_argument_errors_are_errors(ctest_t *test) {
    notify_answered refusal = view_bench_refusal(NOTIFY_REJECT_UNKNOWN, 1);
    notify_answered bad = view_bench_marked(NOTIFY_OUTCOME_BAD_ARGUMENTS, 0, 0);
    view_bench_reply reply = {.is_error = true, .text = "notification_id: required.\n"};
    CHECK(test, seeded());
    CHECK_EQ_STR(test, view_bench_error(&refusal), "Refused: the change is not valid (reason 2); nothing changed.\n");
    bad.text_bytes = 26;
    CHECK(test, notify_view_bench_says(&bad, "notification_id: required.", &reply));
}

static void t_a_refused_reservation_emits_nothing_and_commits_nothing(ctest_t *test) {
    static view_bench_run run;
    notify_answered list = view_bench_open_list(0);
    CHECK(test, seeded());
    run.reads = 2;
    run.refuse = true;
    CHECK(test, !view_bench_run_is(&list, "", 0, &run));
    CHECK_EQ_U64(test, run.reserves, 1);
    CHECK_EQ_U64(test, run.commits, 0);
}

static void t_the_module_reads_two_selectors_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, notify_view_module.read_count, 2u);
    CHECK_EQ_STR(test, notify_view_module.reads[0].selector, "notify.list");
    CHECK_EQ_STR(test, notify_view_module.reads[1].selector, "front.people");
    CHECK_EQ_U64(test, notify_view_module.reads[0].bytes, sizeof(alerts_list));
    CHECK_EQ_U64(test, notify_view_module.reads[1].bytes, sizeof(front_people_people));
    CHECK_EQ_U64(test, notify_view_module.handler_count, 1u);
    CHECK_EQ_U64(test, notify_view_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, notify_view_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, notify_view_module.handlers[0].kind, NOTIFY_ANSWERED);
    CHECK_EQ_U64(test, notify_view_module.handlers[0].emits[0].kind, MCP_CALL_REPLY);
    CHECK(test, notify_view_module.handlers[0].emits[0].entry == &call_reply_entry);
    CHECK_EQ_U64(test, notify_view_module.state_bytes, 0u);
    CHECK_EQ_U64(test, notify_view_module.scratch_bytes, 0u);
    CHECK_EQ_U64(test, notify_view_module.selector_count, 0u);
}

static void t_the_module_is_named_after_its_subsystem(ctest_t *test) {
    CHECK_EQ_STR(test, notify_view_module.name, "notify.view");
    CHECK(test, notify_view_module.handlers[0].entry == &notify_answered_entry);
    CHECK_EQ_U64(test, notify_view_module.handlers[0].least, NOTIFY_ANSWERED_BYTES);
}

CTEST_SUITE("notify_view_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"every_refusal_reason_gets_one_reply", t_every_refusal_reason_gets_one_reply},
            {"changed_and_read_answers_are_not_errors", t_changed_and_read_answers_are_not_errors},
            {"refusals_and_argument_errors_are_errors", t_refusals_and_argument_errors_are_errors},
            {"a_refused_reservation_emits_nothing_and_commits_nothing",
             t_a_refused_reservation_emits_nothing_and_commits_nothing},
            {"the_module_reads_two_selectors_and_emits_one_kind", t_the_module_reads_two_selectors_and_emits_one_kind},
            {"the_module_is_named_after_its_subsystem", t_the_module_is_named_after_its_subsystem})
