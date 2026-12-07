#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static const char k_reason[] = "Paper copy checked";

static direct_sink sink;

static int32_t october(void) {
    return world_month("2026-10");
}

static bool last_answer(books_answered *answered) {
    return monthend_bench_count() > 0u && monthend_bench_answered(monthend_bench_count() - 1u, answered);
}

static bool tail_is(const char *expected) {
    uint32_t length = 0;
    const unsigned char *payload = monthend_bench_payload(monthend_bench_count() - 1u, &length);
    size_t bytes = strlen(expected);
    return payload != NULL && length == sizeof(books_answered) + bytes &&
           memcmp(payload + sizeof(books_answered), expected, bytes) == 0;
}

static void t_a_waiver_answers_done_with_its_fields_and_note(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_FISCAL, 3, k_reason);
    books_answered answered;
    mark.request.report = BOOKS_REPORT_VAT;
    CHECK(test, monthend_bench_open());
    CHECK_EQ_U64(test, world_mark_outcome(&mark), BENCH_ACCEPTED);
    CHECK(test, last_answer(&answered));
    CHECK_EQ_U64(test, monthend_bench_kind(1), BOOKS_ANSWERED_STATUS);
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, answered.reason, 0);
    CHECK_EQ_I64(test, answered.month_day, october());
    CHECK_EQ_U64(test, answered.checklist_item, BOOKS_ITEM_FISCAL);
    CHECK_EQ_U64(test, answered.mark, BOOKS_MARK_WAIVE);
    CHECK_EQ_U64(test, answered.mark_subject, 3);
    CHECK_EQ_U64(test, answered.report, BOOKS_REPORT_VAT);
    CHECK_EQ_U64(test, answered.what, 0);
    CHECK_EQ_U64(test, answered.text_bytes, strlen(k_reason));
    CHECK(test, tail_is(k_reason));
}

static world_mark cash_waiver(void) {
    return world_waiver(october(), BOOKS_ITEM_CASH, 0, k_reason);
}

static void check_what(ctest_t *test, uint64_t what) {
    books_answered answered;
    CHECK(test, last_answer(&answered));
    CHECK_EQ_U64(test, answered.what, what);
}

static void check_the_waiver_is_withdrawn(ctest_t *test) {
    world_mark withdraw = cash_waiver();
    withdraw.request.action = BOOKS_MARK_WITHDRAW;
    world_set_note(&withdraw, NULL);
    CHECK_EQ_U64(test, world_mark_outcome(&withdraw), BENCH_ACCEPTED);
    check_what(test, BOOKS_MARK_WAIVE);
    CHECK(test, tail_is(""));
}

static uint8_t waiver_outcome(void) {
    world_mark waive = cash_waiver();
    return world_mark_outcome(&waive);
}

static uint8_t paper_outcome(uint8_t action) {
    world_mark paper = world_confirm(october(), BOOKS_ITEM_PAPER_INVOICES_SCANNED, action, NULL);
    return world_mark_outcome(&paper);
}

static void t_a_withdraw_answer_names_what_it_withdrew(ctest_t *test) {
    CHECK(test, monthend_bench_open());
    CHECK_EQ_U64(test, waiver_outcome(), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, paper_outcome(BOOKS_MARK_CONFIRM), BENCH_ACCEPTED);
    check_the_waiver_is_withdrawn(test);
    CHECK_EQ_U64(test, paper_outcome(BOOKS_MARK_WITHDRAW), BENCH_ACCEPTED);
    check_what(test, BOOKS_MARK_CONFIRM);
    CHECK_EQ_U64(test, paper_outcome(BOOKS_MARK_WITHDRAW), BOOKS_MONTHEND_REJECT_NOT_MARKED);
    check_what(test, 0);
}

static void t_an_unchanged_mark_answers_unchanged_alone(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, k_reason);
    books_answered answered;
    CHECK(test, monthend_bench_open());
    CHECK_EQ_U64(test, world_mark_outcome(&mark), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, world_mark_outcome(&mark), BENCH_NOTHING);
    CHECK_EQ_U64(test, monthend_bench_count(), 1);
    CHECK(test, last_answer(&answered));
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_UNCHANGED);
}

static void t_a_refusal_answers_refused_after_its_rejected_fact(ctest_t *test) {
    world_mark mark = world_confirm(october(), BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM, NULL);
    books_answered answered;
    CHECK(test, monthend_bench_open());
    CHECK_EQ_U64(test, world_mark_outcome(&mark), BOOKS_MONTHEND_REJECT_NOT_CLOSED);
    CHECK_EQ_U64(test, monthend_bench_count(), 2);
    CHECK_EQ_U64(test, monthend_bench_kind(0), BOOKS_MONTHEND_REJECTED);
    CHECK(test, last_answer(&answered));
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answered.reason, BOOKS_MONTHEND_REJECT_NOT_CLOSED);
    CHECK_EQ_U64(test, answered.checklist_item, BOOKS_ITEM_PACKAGE_SENT);
}

static void t_a_reopen_answer_counts_the_reopens_and_echoes_the_reason(ctest_t *test) {
    world_reopen reopen = world_reopening(october(), k_reason);
    books_answered answered;
    CHECK(test, monthend_bench_open());
    CHECK(test, world_close_month(october()));
    CHECK_EQ_U64(test, world_reopen_outcome(&reopen), BENCH_ACCEPTED);
    CHECK(test, last_answer(&answered));
    CHECK_EQ_U64(test, monthend_bench_kind(1), BOOKS_ANSWERED_STATUS);
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, answered.reopens, 1);
    CHECK_EQ_U64(test, answered.reopens, monthend_month_of(bench_months(), october())->reopens);
    CHECK(test, tail_is(k_reason));
    CHECK_EQ_U64(test, world_reopen_outcome(&reopen), BOOKS_MONTHEND_REJECT_NOT_CLOSED);
    CHECK(test, last_answer(&answered));
    CHECK_EQ_U64(test, answered.reopens, 1);
}

static void t_a_class_answer_goes_to_the_pnl_view_with_the_eik(ctest_t *test) {
    world_class entry = world_class_of(world_eik_long, BOOKS_CLASS_RENT);
    books_answered answered;
    CHECK(test, monthend_bench_open());
    CHECK_EQ_U64(test, world_class_outcome(&entry), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, monthend_bench_kind(1), BOOKS_ANSWERED_PNL);
    CHECK(test, last_answer(&answered));
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, answered.supplier_class, BOOKS_CLASS_RENT);
    CHECK_EQ_I64(test, answered.month_day, 0);
    CHECK(test, tail_is(world_eik_long));
}

static void t_the_answer_copies_the_call_whole(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, k_reason);
    books_answered answered;
    CHECK(test, monthend_bench_open());
    mark.request.call.starts = 77;
    mark.request.call.ticket.tool = 5;
    mark.request.call.address.slot = 4;
    CHECK_EQ_U64(test, world_mark_outcome(&mark), BENCH_ACCEPTED);
    CHECK(test, last_answer(&answered));
    CHECK_EQ_MEM(test, &answered.call, sizeof answered.call, &mark.request.call, sizeof mark.request.call);
}

static void t_the_outputs_are_caused_by_the_request_in_its_step(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, k_reason);
    bench_request request = {.kind = BOOKS_MONTHEND_CONFIRM, .length = sizeof mark.request, .payload = &mark.request,
                             .seconds = mark.seconds};
    uint64_t cause;
    CHECK(test, monthend_bench_open());
    cause = evtest_next_seq(&monthend_bench_kit()->bench);
    CHECK_EQ_I64(test, monthend_bench_deliver(&request), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&monthend_bench_kit()->bench, cause, mark.seconds * BENCH_MICROS));
}

static void t_a_call_outside_its_ranges_is_dropped_without_an_answer(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, k_reason);
    bench_request request = {.kind = BOOKS_MONTHEND_CONFIRM, .length = sizeof mark.request, .payload = &mark.request,
                             .seconds = mark.seconds};
    CHECK(test, monthend_bench_open());
    mark.request.call.ticket.tool = CALL_TOOL_MAX + 1;
    monthend_bench_direct(&request, bench_months(), mark.seconds * BENCH_MICROS, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    mark.request.call.ticket.tool = BENCH_TOOL;
    mark.request.call.address.system = 0;
    monthend_bench_direct(&request, bench_months(), mark.seconds * BENCH_MICROS, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    mark.request.call.address.system = BENCH_SYSTEM;
    mark.request.call.args_bytes = CALL_ARGS_MAX + 1;
    monthend_bench_direct(&request, bench_months(), mark.seconds * BENCH_MICROS, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    mark.request.call.args_bytes = CALL_ARGS_MAX;
    monthend_bench_direct(&request, bench_months(), mark.seconds * BENCH_MICROS, &sink);
    CHECK_EQ_U64(test, sink.commits, 2);
    monthend_bench_direct(&request, NULL, mark.seconds * BENCH_MICROS, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

CTEST_SUITE("monthend_answer",
    {"a_waiver_answers_done_with_its_fields_and_note", t_a_waiver_answers_done_with_its_fields_and_note},
    {"a_withdraw_answer_names_what_it_withdrew", t_a_withdraw_answer_names_what_it_withdrew},
    {"an_unchanged_mark_answers_unchanged_alone", t_an_unchanged_mark_answers_unchanged_alone},
    {"a_refusal_answers_refused_after_its_rejected_fact", t_a_refusal_answers_refused_after_its_rejected_fact},
    {"a_reopen_answer_counts_the_reopens_and_echoes_the_reason",
     t_a_reopen_answer_counts_the_reopens_and_echoes_the_reason},
    {"a_class_answer_goes_to_the_pnl_view_with_the_eik", t_a_class_answer_goes_to_the_pnl_view_with_the_eik},
    {"the_answer_copies_the_call_whole", t_the_answer_copies_the_call_whole},
    {"the_outputs_are_caused_by_the_request_in_its_step", t_the_outputs_are_caused_by_the_request_in_its_step},
    {"a_call_outside_its_ranges_is_dropped_without_an_answer",
     t_a_call_outside_its_ranges_is_dropped_without_an_answer})
