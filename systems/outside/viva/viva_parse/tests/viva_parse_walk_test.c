#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { FULL_PAGE = VIVA_PARSE_TXN_PAGE_ROWS, PAGE_STEPS = 8, RETRY_S = 45 };

static uint64_t walk_go;
static viva_parse_walk before;

static bool first_slice(uint32_t rows) {
    viva_arg arg = viva_parse_bench_arg();
    arg.page = 1;
    if (!viva_parse_bench_open()) return false;
    walk_go = bench_go(VIVA_OP_ACCOUNT_TXNS, &arg);
    return walk_go != 0 && bench_answer_blob(200, fx_txn_page(rows)) == EVTEST_OK;
}

static bool txns_in_order(uint32_t rows) {
    uint8_t expected[BANK_ID_BYTES];
    bank_wallet_txn txn;
    bool same = viva_parse_bench_count(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN) == rows;
    for (uint32_t nth = 0; same && nth < rows; nth++) {
        viva_parse_fx_id(fx_numbered_uuid("5e6f7a8b-9c0d-4e1f-a2b3-", nth + 1u), expected);
        same = bench_take(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, nth, &txn, sizeof txn) &&
               memcmp(txn.txn_id, expected, sizeof expected) == 0;
    }
    return same;
}

static void t_a_page_of_500_transactions_takes_8_steps(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, first_slice(FULL_PAGE));
    CHECK_EQ_U64(test, bench_step_outputs(), VIVA_PARSE_SLICE_ROWS + 1);
    CHECK_EQ_U64(test, viva_parse_bench_count(VIVA_PARSE_NEXT), 1);
    CHECK_EQ_U64(test, bench_walk()->walking, 1);
    CHECK_EQ_U64(test, bench_walk()->slices, 1);
    parsed = viva_parse_bench_finish(1);
    CHECK_EQ_U64(test, parsed.steps, PAGE_STEPS);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.done.rows, FULL_PAGE);
    CHECK_EQ_U64(test, parsed.done.put, FULL_PAGE);
    CHECK_EQ_U64(test, parsed.done.flags, 0);
    CHECK_EQ_U64(test, parsed.commands, FULL_PAGE);
    CHECK_EQ_U64(test, viva_parse_bench_count(VIVA_PARSE_SLICE), PAGE_STEPS - 1);
    CHECK_EQ_U64(test, viva_parse_bench_count(VIVA_PARSE_NEXT), PAGE_STEPS - 1);
    CHECK(test, txns_in_order(FULL_PAGE));
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK_EQ_U64(test, bench_walk()->slices, 0);
}

static bool next_at_row(uint32_t nth, core_str_t doc) {
    viva_parse_next next;
    if (!bench_take(VIVA_PARSE_NEXT, nth, &next, sizeof next)) return false;
    if (next.rows != (nth + 1u) * VIVA_PARSE_SLICE_ROWS || next.go_seq != walk_go) return false;
    if (next.offset == 0 || next.offset >= doc.len || next.phase != VIVA_PARSE_PHASE_ROWS) return false;
    return doc.ptr[next.offset] == '{' && doc.ptr[next.offset - 1u] == ',';
}

static void t_each_slice_resumes_at_its_stored_offset(ctest_t *test) {
    core_str_t doc;
    uint32_t last = 0;
    CHECK(test, first_slice(FULL_PAGE));
    doc = fx_doc();
    (void)viva_parse_bench_finish(1);
    for (uint32_t nth = 0; nth < PAGE_STEPS - 1; nth++) {
        viva_parse_next next;
        CHECK(test, next_at_row(nth, doc));
        CHECK(test, bench_take(VIVA_PARSE_NEXT, nth, &next, sizeof next));
        CHECK(test, next.offset > last);
        last = next.offset;
    }
}

static void t_the_page_is_read_through_one_window_per_call(ctest_t *test) {
    CHECK(test, first_slice(FULL_PAGE));
    CHECK_EQ_U64(test, viva_parse_bench_finish(1).steps, PAGE_STEPS);
    CHECK_EQ_U64(test, bench_blob_reads(), PAGE_STEPS);
    CHECK_EQ_U64(test, bench_blob_reads_most(), 1);
}

static void t_a_page_of_832_rows_takes_13_steps(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, first_slice(VIVA_PARSE_ROWS_MAX));
    parsed = viva_parse_bench_finish(1);
    CHECK_EQ_U64(test, parsed.steps, VIVA_PARSE_SLICES_MAX);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.rows, VIVA_PARSE_ROWS_MAX);
    CHECK(test, first_slice(VIVA_PARSE_ROWS_MAX + 1));
    parsed = viva_parse_bench_finish(1);
    CHECK_EQ_U64(test, parsed.steps, 1);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_TOO_LARGE);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_MALFORMED);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 1);
}

static void t_an_inline_answer_over_one_slice_is_a_bad_answer(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = bench_parse_inline(VIVA_OP_SALES, &arg, 200, fx_sales_page(VIVA_PARSE_SLICE_ROWS));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.commands, VIVA_PARSE_SLICE_ROWS);
    parsed = bench_parse_inline(VIVA_OP_SALES, &arg, 200, fx_sales_page(VIVA_PARSE_SLICE_ROWS + 1));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_MALFORMED);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 1);
    arg.page = 1;
    parsed = bench_parse_inline(VIVA_OP_BENEFICIARIES, &arg, 200, fx_payee_page(VIVA_PARSE_PAYEES_SLICE + 1));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 1);
}

static bool failed_read(void) {
    outcall_result result;
    viva_done done;
    if (!viva_parse_bench_result(&result)) return false;
    memcpy(&done, result.done_arg, sizeof done);
    return result.outcome == OUTCALL_OUTCOME_BAD_ANSWER && result.exchanged == 1 &&
           done.answer == VIVA_ANSWER_MALFORMED && result.go_seq == walk_go && done.put == 0;
}

static void t_a_missing_blob_ends_the_walk_as_a_failed_read(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    CHECK(test, first_slice(FULL_PAGE));
    bench_blob_missing(true);
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_kind_at(0), VIVA_PARSE_SLICE);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 2);
    CHECK(test, failed_read());
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK(test, viva_parse_bench_open());
    walk_go = bench_go(VIVA_OP_WALLETS, &arg);
    bench_blob_missing(true);
    CHECK_EQ_U64(test, bench_answer_blob(200, fx_json("[]")), EVTEST_OK);
    CHECK(test, failed_read());
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, first_slice(FULL_PAGE));
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->next.rows, 2 * VIVA_PARSE_SLICE_ROWS);
    before = *bench_walk();
    viva_parse_bench_refusing(true);
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_walk()->wake_s, 0);
    before.wake_s = 0;
    CHECK_EQ_MEM(test, bench_walk(), sizeof before, &before, sizeof before);
    viva_parse_bench_refusing(false);
    parsed = viva_parse_bench_finish(1);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, txns_in_order(FULL_PAGE));
}

static void t_a_refused_first_slice_leaves_no_walk(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    arg.page = 1;
    CHECK(test, viva_parse_bench_open());
    walk_go = bench_go(VIVA_OP_ACCOUNT_TXNS, &arg);
    viva_parse_bench_refusing(true);
    CHECK_EQ_U64(test, bench_answer_blob(200, fx_txn_page(FULL_PAGE)), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    viva_parse_bench_refusing(false);
    CHECK_EQ_U64(test, bench_answer_blob(200, fx_txn_page(FULL_PAGE)), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_finish(1).outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, txns_in_order(FULL_PAGE));
}

static void t_a_walk_open_at_a_restart_is_dropped(ctest_t *test) {
    CHECK(test, first_slice(FULL_PAGE));
    CHECK_EQ_U64(test, evtest_kit_start(viva_parse_bench_kit(), 2, viva_parse_bench_now() * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
    CHECK_EQ_U64(test, bench_answer_blob(200, fx_txn_page(3)), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
}

static void t_a_slice_not_of_the_open_walk_is_not_read(ctest_t *test) {
    viva_parse_slice slice;
    CHECK(test, first_slice(FULL_PAGE));
    memset(&slice, 0, sizeof slice);
    slice.go_seq = walk_go;
    memcpy(slice.hash, bench_walk()->next.hash, sizeof slice.hash);
    slice.offset = bench_walk()->next.offset + 1u;
    slice.rows = bench_walk()->next.rows;
    CHECK_EQ_U64(test, viva_parse_bench_deliver(VIVA_PARSE_SLICE, &slice, sizeof slice), EVTEST_OK);
    CHECK_EQ_U64(test, bench_step_outputs(), 0);
    slice.offset = bench_walk()->next.offset;
    slice.phase = VIVA_PARSE_PHASE_PAYEES;
    CHECK_EQ_U64(test, viva_parse_bench_deliver(VIVA_PARSE_SLICE, &slice, sizeof slice), EVTEST_OK);
    CHECK_EQ_U64(test, bench_step_outputs(), 0);
    slice.phase = VIVA_PARSE_PHASE_ROWS;
    slice.hash[1] ^= 1u;
    CHECK_EQ_U64(test, viva_parse_bench_deliver(VIVA_PARSE_SLICE, &slice, sizeof slice), EVTEST_OK);
    CHECK_EQ_U64(test, bench_step_outputs(), 0);
    slice.hash[1] ^= 1u;
    CHECK_EQ_U64(test, viva_parse_bench_deliver(VIVA_PARSE_SLICE, &slice, sizeof slice), EVTEST_OK);
    CHECK_EQ_U64(test, bench_step_outputs(), VIVA_PARSE_SLICE_ROWS + 1);
}

static void t_an_answer_while_a_walk_is_open_is_ignored(ctest_t *test) {
    CHECK(test, first_slice(FULL_PAGE));
    before = *bench_walk();
    bench_forget();
    CHECK_EQ_U64(test, bench_answer_blob(200, fx_txn_page(3)), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
    CHECK_EQ_U64(test, viva_parse_bench_answer(429, fx_json("")), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
}

static void t_a_walk_result_keeps_the_retry_after_of_its_answer(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    outcall_answered answered;
    CHECK(test, viva_parse_bench_open());
    arg.page = 1;
    walk_go = bench_go(VIVA_OP_ACCOUNT_TXNS, &arg);
    answered = bench_answered_of(200);
    answered.in_blob = 1;
    answered.retry_after_s = RETRY_S;
    CHECK_EQ_U64(test, viva_parse_bench_answered(&answered, fx_txn_page(FULL_PAGE)), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_finish(1).retry_after_s, RETRY_S);
}

static void t_a_sales_walk_marks_its_start_first_and_its_pass_last(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    arg.flags = VIVA_ARG_LAST_WINDOW;
    arg.mark_utc = BENCH_WINTER_TO;
    parsed = bench_parse(VIVA_OP_SALES, &arg, 200, fx_sales_page(2 * VIVA_PARSE_SLICE_ROWS + 1));
    CHECK_EQ_U64(test, parsed.steps, 3);
    CHECK_EQ_U64(test, parsed.commands, 2 * VIVA_PARSE_SLICE_ROWS + 3);
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_STARTED_FROM_CONFIG | VIVA_DONE_MARKED);
    CHECK_EQ_U64(test, bench_kind_at(0), OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO);
    CHECK_EQ_U64(test, viva_parse_bench_count(OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO), 2);
    CHECK(test, viva_parse_bench_find(OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO, 1) > viva_parse_bench_find(VIVA_PARSE_SLICE, 1));
}

static void t_a_lost_call_closes_the_walk(ctest_t *test) {
    outcall_done done;
    CHECK(test, first_slice(FULL_PAGE));
    memset(&done, 0, sizeof done);
    done.call = BENCH_CALL;
    done.service = BENCH_SERVICE;
    done.operation = VIVA_OP_ACCOUNT_TXNS;
    done.outcome = OUTCALL_OUTCOME_LOST;
    CHECK_EQ_U64(test, viva_parse_bench_fold(VIVA_OUTCALL_DONE, &done, sizeof done, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
}

CTEST_SUITE("viva_parse_walk", {"a_page_of_500_transactions_takes_8_steps", t_a_page_of_500_transactions_takes_8_steps},
            {"each_slice_resumes_at_its_stored_offset", t_each_slice_resumes_at_its_stored_offset},
            {"the_page_is_read_through_one_window_per_call", t_the_page_is_read_through_one_window_per_call},
            {"a_page_of_832_rows_takes_13_steps", t_a_page_of_832_rows_takes_13_steps},
            {"an_inline_answer_over_one_slice_is_a_bad_answer", t_an_inline_answer_over_one_slice_is_a_bad_answer},
            {"a_missing_blob_ends_the_walk_as_a_failed_read", t_a_missing_blob_ends_the_walk_as_a_failed_read},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_first_slice_leaves_no_walk", t_a_refused_first_slice_leaves_no_walk},
            {"a_walk_open_at_a_restart_is_dropped", t_a_walk_open_at_a_restart_is_dropped},
            {"a_slice_not_of_the_open_walk_is_not_read", t_a_slice_not_of_the_open_walk_is_not_read},
            {"an_answer_while_a_walk_is_open_is_ignored", t_an_answer_while_a_walk_is_open_is_ignored},
            {"a_walk_result_keeps_the_retry_after_of_its_answer", t_a_walk_result_keeps_the_retry_after_of_its_answer},
            {"a_sales_walk_marks_its_start_first_and_its_pass_last",
             t_a_sales_walk_marks_its_start_first_and_its_pass_last},
            {"a_lost_call_closes_the_walk", t_a_lost_call_closes_the_walk})
