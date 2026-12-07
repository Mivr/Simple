#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

enum { FULL_PAGE = 100, FIRST_ID = 201, OTHER_SYSTEM = 4, MARK_UTC = 1764900000 };

static const char one_receipt[] = "{'status':1,'data':{'OperationID':5021,'OperationStatus':'NORMAL','OperationType':'Sell',"
                                  "'OperationCompleteDate':'2025-12-05 22:00:00','OperationCashRegisterID':4,"
                                  "'OperationPayments':[{'PaymentPayTypeID':1,'PaymentSum':'2.00000'}]}}";

static icash_arg window(void) {
    icash_arg arg = receipts_bench_arg();
    arg.offset = 200;
    arg.prev_id = 200;
    arg.count = 200;
    return arg;
}

static bool page_read(void) {
    icash_arg arg = window();
    return receipts_bench_parse(ICASH_OP_OPEN, &arg, bench_open_page(FIRST_ID, 3, "203")).outcome == OUTCALL_OUTCOME_OK;
}

static uint64_t seq_of(uint16_t kind, uint32_t nth) {
    uint32_t index = receipts_bench_find(kind, nth);
    return index == BENCH_NO_INDEX ? 0 : bench_record_at(index)->seq;
}

static bool answered_once(uint16_t operation, const icash_arg *arg) {
    icash_pull_again again;
    if (evtest_output_count(&receipts_bench_kit()->bench) != 1 || !receipts_bench_output(ICASH_PULL_AGAIN, &again, sizeof again)) {
        return false;
    }
    return again.operation == operation && memcmp(again.arg, arg, sizeof again.arg) == 0;
}

static bool answered_nothing(void) {
    return evtest_output_count(&receipts_bench_kit()->bench) == 0;
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    icash_arg arg = window();
    CHECK(test, page_read());
    CHECK_EQ_U64(test, receipts_bench_refused(seq_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, 1), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_OPEN, &arg));
    CHECK_EQ_U64(test, bench_receipts()->last.again, 1);
}

static void t_the_book_remembers_the_seqs_of_its_own_puts(ctest_t *test) {
    icash_arg arg = window();
    const icash_parse_receipts_range *last;
    CHECK(test, page_read());
    last = &bench_receipts()->last;
    CHECK_EQ_U64(test, last->used, 1);
    CHECK_EQ_U64(test, last->low_seq, seq_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, 0));
    CHECK_EQ_U64(test, last->high_seq, seq_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, 2));
    CHECK_EQ_U64(test, last->operation, ICASH_OP_OPEN);
    CHECK(test, memcmp(last->arg, &arg, sizeof arg) == 0);
    CHECK_EQ_U64(test, bench_receipts()->current.used, 0);
}

static bool walk_open(void) {
    icash_arg arg = receipts_bench_arg();
    outcall_answered answered;
    uint64_t go_seq;
    if (!receipts_bench_reset()) return false;
    go_seq = receipts_bench_go(ICASH_OP_OPEN, &arg);
    answered = receipts_bench_answered(go_seq);
    return go_seq != 0 && receipts_bench_answer_blob(&answered, bench_open_page(FIRST_ID, FULL_PAGE, "100")) == EVTEST_OK;
}

static void t_a_refusal_in_the_walk_in_progress_is_answered(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    const icash_parse_receipts_range *current;
    CHECK(test, walk_open());
    current = &bench_receipts()->current;
    CHECK_EQ_U64(test, current->used, 1);
    CHECK_EQ_U64(test, current->low_seq, seq_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, 0));
    CHECK_EQ_U64(test, current->high_seq, seq_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, 63));
    CHECK_EQ_U64(test, current->operation, ICASH_OP_OPEN);
    CHECK_EQ_U64(test, receipts_bench_refused(current->high_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_OPEN, &arg));
    CHECK_EQ_U64(test, receipts_bench_refused(current->low_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_outside_both_ranges_answers_nothing(ctest_t *test) {
    uint64_t low, high;
    CHECK(test, page_read());
    low = bench_receipts()->last.low_seq;
    high = bench_receipts()->last.high_seq;
    CHECK_EQ_U64(test, receipts_bench_refused(low - 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, receipts_bench_refused(high + 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, receipts_bench_refused(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    CHECK(test, page_read());
    CHECK_EQ_U64(test, receipts_bench_refused(bench_receipts()->last.low_seq, OTHER_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, receipts_bench_refused(bench_receipts()->last.low_seq, 0), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    icash_arg arg = window();
    uint64_t seq;
    CHECK(test, page_read());
    seq = bench_receipts()->last.low_seq;
    CHECK_EQ_U64(test, receipts_bench_refused(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_OPEN, &arg));
    CHECK_EQ_U64(test, receipts_bench_refused(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, receipts_bench_refused(seq + 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    CHECK(test, receipts_bench_reset());
    CHECK_EQ_U64(test, receipts_bench_refused(1, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK(test, receipts_bench_parse(ICASH_OP_COMPLETED, &arg, "{'status':1,'data':{'Data':[]}}").ended);
    CHECK_EQ_U64(test, receipts_bench_refused(seq_of(ICASH_OUTCALL_RESULT, 0), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK(test, receipts_bench_parse(ICASH_OP_OPEN, &arg, "{'status':1,'data':{'Data':[]}}").ended);
    CHECK_EQ_U64(test, receipts_bench_refused(seq_of(ICASH_LISTED, 0), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, page_read());
    CHECK_EQ_U64(test, receipts_bench_refused(bench_receipts()->last.high_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&receipts_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&receipts_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ICASH_PULL_AGAIN);
    CHECK(test, head.kind / EV_SCOPE_KINDS == ICASH_SCOPE);
}

static void t_a_receipt_answers_with_its_own_id(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    arg.item_id = 5021;
    CHECK_EQ_U64(test, receipts_bench_parse(ICASH_OP_RECEIPT, &arg, one_receipt).outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_receipts()->last.operation, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(test, receipts_bench_refused(seq_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, 0), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_RECEIPT, &arg));
}

static void t_a_refused_mark_answers_with_its_window(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    arg.mark_utc = MARK_UTC;
    CHECK_EQ_U64(test, receipts_bench_parse(ICASH_OP_COMPLETED, &arg, "{'status':1,'data':{'Data':[]}}").outcome,
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, receipts_bench_refused(seq_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_TAKEN_UP_TO, 0), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_COMPLETED, &arg));
}

static void t_a_deleted_walk_answers_with_its_window(ctest_t *test) {
    icash_arg arg = window();
    bench_row row = bench_normal_row();
    row.status = "'DELETED'";
    bench_list_begin();
    bench_list_many(FIRST_ID, 2, &row);
    CHECK_EQ_U64(test, bench_list_finish(ICASH_OP_DELETED, &arg, "2").outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, receipts_bench_refused(seq_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, 1), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_DELETED, &arg));
}

CTEST_SUITE("icash_parse_receipts_forward",
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"the_book_remembers_the_seqs_of_its_own_puts", t_the_book_remembers_the_seqs_of_its_own_puts},
            {"a_refusal_in_the_walk_in_progress_is_answered", t_a_refusal_in_the_walk_in_progress_is_answered},
            {"a_refusal_outside_both_ranges_answers_nothing", t_a_refusal_outside_both_ranges_answers_nothing},
            {"a_refusal_from_another_system_number_answers_nothing",
             t_a_refusal_from_another_system_number_answers_nothing},
            {"a_second_refusal_for_the_same_forward_answers_nothing",
             t_a_second_refusal_for_the_same_forward_answers_nothing},
            {"a_refusal_for_a_request_never_forwarded_answers_nothing",
             t_a_refusal_for_a_request_never_forwarded_answers_nothing},
            {"a_refusal_routed_back_forwards_nothing", t_a_refusal_routed_back_forwards_nothing},
            {"a_receipt_answers_with_its_own_id", t_a_receipt_answers_with_its_own_id},
            {"a_refused_mark_answers_with_its_window", t_a_refused_mark_answers_with_its_window},
            {"a_deleted_walk_answers_with_its_window", t_a_deleted_walk_answers_with_its_window})
