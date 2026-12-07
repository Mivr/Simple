#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { OTHER_SYSTEM = 4, SMALL_PAGE = 3, FULL_PAGE = VIVA_PARSE_TXN_PAGE_ROWS };

static viva_arg search_arg(void) {
    viva_arg arg = bench_window_arg();
    arg.page = 2;
    return arg;
}

static bool page_read(uint32_t rows) {
    viva_arg arg = search_arg();
    if (!viva_parse_bench_open()) return false;
    return bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, fx_txn_page(rows)).outcome == OUTCALL_OUTCOME_OK;
}

static uint64_t seq_of(uint16_t kind, uint32_t nth) {
    uint64_t seq = 0;
    return viva_parse_bench_record(kind, nth, NULL, &seq) == NULL ? 0 : seq;
}

static bool answered_once(uint16_t operation, const viva_arg *arg) {
    viva_pull_again again;
    if (bench_step_outputs() != 1 || bench_kind_at(viva_parse_bench_total() - 1u) != VIVA_PULL_AGAIN) return false;
    if (!bench_take(VIVA_PULL_AGAIN, viva_parse_bench_count(VIVA_PULL_AGAIN) - 1u, &again, sizeof again)) return false;
    return again.operation == operation && memcmp(again.arg, arg, sizeof again.arg) == 0;
}

static bool answered_nothing(void) {
    return bench_step_outputs() == 0;
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    viva_arg arg = search_arg();
    CHECK(test, page_read(SMALL_PAGE));
    CHECK_EQ_U64(test, viva_parse_bench_refusal(seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, 1), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK_EQ_U64(test, bench_walk()->ended.answered, 1);
}

static void t_the_book_remembers_the_seqs_of_its_own_puts(ctest_t *test) {
    viva_arg arg = search_arg();
    const viva_parse_range *ended;
    CHECK(test, page_read(SMALL_PAGE));
    ended = &bench_walk()->ended;
    CHECK_EQ_U64(test, ended->held, 1);
    CHECK_EQ_U64(test, ended->first_seq, seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, 0));
    CHECK_EQ_U64(test, ended->last_seq, seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, SMALL_PAGE - 1));
    CHECK_EQ_U64(test, ended->operation, VIVA_OP_ACCOUNT_TXNS);
    CHECK_EQ_MEM(test, ended->arg, sizeof arg, &arg, sizeof arg);
    CHECK_EQ_U64(test, bench_walk()->current.held, 0);
}

static void t_a_refusal_in_the_walk_in_progress_is_answered(ctest_t *test) {
    viva_arg arg = search_arg();
    const viva_parse_range *current;
    CHECK(test, viva_parse_bench_open());
    CHECK(test, bench_go(VIVA_OP_ACCOUNT_TXNS, &arg) != 0);
    CHECK_EQ_U64(test, bench_answer_blob(200, fx_txn_page(FULL_PAGE)), EVTEST_OK);
    current = &bench_walk()->current;
    CHECK_EQ_U64(test, current->held, 1);
    CHECK_EQ_U64(test, current->first_seq, seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, 0));
    CHECK_EQ_U64(test, current->last_seq, seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, VIVA_PARSE_SLICE_ROWS - 1));
    CHECK_EQ_U64(test, viva_parse_bench_refusal(current->last_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK_EQ_U64(test, viva_parse_bench_refusal(current->first_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_range_grows_over_the_slices_of_its_walk(ctest_t *test) {
    viva_arg arg = search_arg();
    CHECK(test, viva_parse_bench_open());
    CHECK(test, bench_go(VIVA_OP_ACCOUNT_TXNS, &arg) != 0);
    CHECK_EQ_U64(test, bench_answer_blob(200, fx_txn_page(FULL_PAGE)), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_finish(1).outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_walk()->ended.first_seq, seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, 0));
    CHECK_EQ_U64(test, bench_walk()->ended.last_seq, seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, FULL_PAGE - 1));
    CHECK_EQ_U64(test, viva_parse_bench_refusal(seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, FULL_PAGE - 2), BENCH_SYSTEM),
                 EVTEST_OK);
    CHECK(test, answered_once(VIVA_OP_ACCOUNT_TXNS, &arg));
}

static void t_a_refusal_outside_the_ranges_answers_nothing(ctest_t *test) {
    uint64_t low, high;
    CHECK(test, page_read(SMALL_PAGE));
    low = bench_walk()->ended.first_seq;
    high = bench_walk()->ended.last_seq;
    CHECK_EQ_U64(test, viva_parse_bench_refusal(low - 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, viva_parse_bench_refusal(high + 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, viva_parse_bench_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_from_another_system_answers_nothing(ctest_t *test) {
    CHECK(test, page_read(SMALL_PAGE));
    CHECK_EQ_U64(test, viva_parse_bench_refusal(bench_walk()->ended.first_seq, OTHER_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, viva_parse_bench_refusal(bench_walk()->ended.first_seq, 0), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_second_refusal_for_the_same_range_answers_nothing(ctest_t *test) {
    viva_arg arg = search_arg();
    uint64_t seq;
    CHECK(test, page_read(SMALL_PAGE));
    seq = bench_walk()->ended.first_seq;
    CHECK_EQ_U64(test, viva_parse_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK_EQ_U64(test, viva_parse_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, viva_parse_bench_refusal(seq + 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_of_the_previous_walk_still_pulls_again(ctest_t *test) {
    viva_arg arg = search_arg();
    viva_arg wallets = viva_parse_bench_arg();
    uint64_t seq;
    CHECK(test, page_read(SMALL_PAGE));
    seq = bench_walk()->ended.first_seq;
    CHECK_EQ_U64(test, bench_parse(VIVA_OP_WALLETS, &wallets, 200, fx_json("[]")).outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_walk()->ended.first_seq, seq);
    CHECK_EQ_U64(test, viva_parse_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(VIVA_OP_ACCOUNT_TXNS, &arg));
}

static void t_a_token_or_a_record_less_answer_is_never_pulled(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    outcall_answered answered;
    CHECK(test, viva_parse_bench_open());
    CHECK(test, bench_go(VIVA_OP_TOKEN, &arg) != 0);
    answered = bench_answered_of(401);
    CHECK_EQ_U64(test, viva_parse_bench_answered(&answered, fx_json("")), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_refusal(seq_of(VIVA_OUTCALL_RESULT, 0), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, bench_walk()->ended.held, 0);
    CHECK_EQ_U64(test, viva_parse_bench_refusal(1, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, page_read(SMALL_PAGE));
    CHECK_EQ_U64(test, viva_parse_bench_refusal(bench_walk()->ended.last_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&viva_parse_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&viva_parse_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, VIVA_PULL_AGAIN);
    CHECK(test, head.kind / EV_SCOPE_KINDS == VIVA_SCOPE);
}

static void t_a_refusal_from_before_a_restart_still_pulls_again(ctest_t *test) {
    viva_arg arg = search_arg();
    uint64_t put_seq;
    CHECK(test, page_read(SMALL_PAGE));
    put_seq = seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, 0);
    CHECK_EQ_U64(test, evtest_kit_start(viva_parse_bench_kit(), 2, viva_parse_bench_now() * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->ended.held, 1);
    CHECK_EQ_U64(test, viva_parse_bench_refusal(put_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(VIVA_OP_ACCOUNT_TXNS, &arg));
}

static void t_a_walk_cut_by_a_restart_keeps_its_range(ctest_t *test) {
    viva_arg arg = search_arg();
    uint64_t put_seq;
    CHECK(test, viva_parse_bench_open());
    CHECK(test, bench_go(VIVA_OP_ACCOUNT_TXNS, &arg) != 0);
    CHECK_EQ_U64(test, bench_answer_blob(200, fx_txn_page(FULL_PAGE)), EVTEST_OK);
    put_seq = seq_of(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, VIVA_PARSE_SLICE_ROWS - 1);
    CHECK_EQ_U64(test, evtest_kit_start(viva_parse_bench_kit(), 2, viva_parse_bench_now() * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK_EQ_U64(test, bench_walk()->current.held, 0);
    CHECK_EQ_U64(test, bench_walk()->ended.last_seq, put_seq);
    CHECK_EQ_U64(test, viva_parse_bench_refusal(put_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(VIVA_OP_ACCOUNT_TXNS, &arg));
}

CTEST_SUITE("viva_parse_forward", {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"the_book_remembers_the_seqs_of_its_own_puts", t_the_book_remembers_the_seqs_of_its_own_puts},
            {"a_refusal_in_the_walk_in_progress_is_answered", t_a_refusal_in_the_walk_in_progress_is_answered},
            {"a_range_grows_over_the_slices_of_its_walk", t_a_range_grows_over_the_slices_of_its_walk},
            {"a_refusal_outside_the_ranges_answers_nothing", t_a_refusal_outside_the_ranges_answers_nothing},
            {"a_refusal_from_another_system_answers_nothing", t_a_refusal_from_another_system_answers_nothing},
            {"a_second_refusal_for_the_same_range_answers_nothing",
             t_a_second_refusal_for_the_same_range_answers_nothing},
            {"a_refusal_of_the_previous_walk_still_pulls_again", t_a_refusal_of_the_previous_walk_still_pulls_again},
            {"a_token_or_a_record_less_answer_is_never_pulled", t_a_token_or_a_record_less_answer_is_never_pulled},
            {"a_refusal_routed_back_forwards_nothing", t_a_refusal_routed_back_forwards_nothing},
            {"a_refusal_from_before_a_restart_still_pulls_again", t_a_refusal_from_before_a_restart_still_pulls_again},
            {"a_walk_cut_by_a_restart_keeps_its_range", t_a_walk_cut_by_a_restart_keeps_its_range})
