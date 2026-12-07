#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { RETRY_MOST = 3600, FULL_PAGE = VIVA_PARSE_TXN_PAGE_ROWS };

static viva_parse_walk image;
static viva_parse_walk before;

static uint64_t go_with(uint16_t operation, uint8_t fill) {
    viva_arg arg;
    memset(&arg, fill, sizeof arg);
    return bench_go(operation, &arg);
}

static bool walk_open(void) {
    viva_arg arg = viva_parse_bench_arg();
    arg.page = 1;
    if (!viva_parse_bench_open() || bench_go(VIVA_OP_ACCOUNT_TXNS, &arg) == 0) return false;
    if (bench_answer_blob(200, fx_txn_page(FULL_PAGE)) != EVTEST_OK) return false;
    image = *bench_walk();
    return image.walking == 1;
}

static bool save(void) {
    return evtest_kit_preset(viva_parse_bench_kit(), "viva.walk", &image, sizeof image) == EVTEST_OK;
}

static bool walk_failed(void) {
    outcall_result result;
    viva_done done;
    if (viva_parse_bench_count(VIVA_PARSE_NEXT) != 0 || !viva_parse_bench_result(&result)) return false;
    memcpy(&done, result.done_arg, sizeof done);
    return result.outcome == OUTCALL_OUTCOME_BAD_ANSWER && done.answer == VIVA_ANSWER_MALFORMED;
}

static void t_a_stored_go_outside_the_parsed_operations_is_not_claimed(ctest_t *test) {
    CHECK(test, viva_parse_bench_open());
    CHECK(test, go_with(UINT16_MAX, 0xFF) != 0);
    CHECK_EQ_I64(test, viva_parse_bench_answer(200, fx_json("[]")), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
    CHECK(test, go_with(VIVA_OP_SALES, 0xFF) != 0);
    CHECK_EQ_I64(test, viva_parse_bench_answer(200, fx_json("[]")), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 1);
    CHECK(test, walk_failed());
}

static viva_parse_next extreme_next(uint64_t go_seq) {
    viva_parse_next next;
    memset(&next, 0, sizeof next);
    next.go_seq = go_seq;
    next.call = BENCH_CALL;
    next.operation = VIVA_OP_ACCOUNT_TXNS;
    next.phase = VIVA_WALK_PHASE_MAX;
    next.offset = VIVA_WALK_BYTES_MAX;
    next.rows = VIVA_WALK_BYTES_MAX;
    memset(next.hash, 0xFF, sizeof next.hash);
    return next;
}

static void t_a_stored_continuation_out_of_range_opens_no_walk(ctest_t *test) {
    viva_parse_next next;
    outcall_answered answered;
    uint64_t go_seq;
    CHECK(test, viva_parse_bench_open());
    go_seq = go_with(VIVA_OP_ACCOUNT_TXNS, 0);
    answered = bench_answered_of(200);
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_OUTCALL_ANSWERED, &answered, sizeof answered, true), EVTEST_OK);
    next = extreme_next(go_seq);
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_PARSE_NEXT, &next, sizeof next, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK_EQ_U64(test, bench_walk()->slices, 0);
    CHECK_EQ_U64(test, bench_walk()->step_first, 0);
    CHECK_EQ_I64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_step_outputs(), 0);
}

static void t_a_continuation_unlike_its_call_ends_the_walk(ctest_t *test) {
    viva_parse_next next;
    CHECK(test, walk_open());
    next = image.next;
    next.arg[0] ^= 1u;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_PARSE_NEXT, &next, sizeof next, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK(test, walk_open());
    next = image.next;
    next.operation = VIVA_OP_SALES;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_PARSE_NEXT, &next, sizeof next, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK(test, walk_open());
    next = image.next;
    next.offset = 0;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_PARSE_NEXT, &next, sizeof next, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK(test, walk_open());
    next = image.next;
    next.rows = VIVA_PARSE_ROWS_MAX + 1u;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_PARSE_NEXT, &next, sizeof next, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
}

static void t_the_slice_count_saturates(ctest_t *test) {
    CHECK(test, walk_open());
    CHECK_EQ_U64(test, image.slices, 1);
    image.slices = UINT8_MAX;
    CHECK(test, save());
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_PARSE_NEXT, &image.next, sizeof image.next, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 1);
    CHECK_EQ_U64(test, bench_walk()->slices, UINT8_MAX);
}

static void t_the_thirteenth_slice_never_pauses(ctest_t *test) {
    CHECK(test, walk_open());
    image.slices = VIVA_PARSE_SLICES_MAX - 2;
    CHECK(test, save());
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_count(VIVA_PARSE_NEXT), 1);
    CHECK_EQ_U64(test, bench_walk()->slices, VIVA_PARSE_SLICES_MAX - 1);
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK(test, walk_failed());
    CHECK_EQ_U64(test, viva_parse_bench_count(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN), VIVA_PARSE_SLICE_ROWS);
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
}

static void t_a_resume_offset_that_misses_its_row_is_a_bad_answer(ctest_t *test) {
    static const int32_t shifts[] = {1, -1, -2};
    for (size_t index = 0; index < sizeof shifts / sizeof shifts[0]; index++) {
        CHECK(test, walk_open());
        image.next.offset = (uint32_t)((int32_t)image.next.offset + shifts[index]);
        CHECK(test, save());
        bench_forget();
        CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
        CHECK(test, walk_failed());
    }
}

static void t_stored_rows_or_phase_off_the_walk_end_it(ctest_t *test) {
    CHECK(test, walk_open());
    image.next.rows = VIVA_PARSE_ROWS_MAX;
    CHECK(test, save());
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK(test, walk_failed());
    CHECK(test, walk_open());
    image.next.phase = VIVA_PARSE_PHASE_PAYEES;
    CHECK(test, save());
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK(test, walk_failed());
    CHECK(test, walk_open());
    image.next.operation = VIVA_OP_BENEFICIARIES;
    CHECK(test, save());
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK(test, walk_failed());
}

static void t_a_stored_answer_holds_at_most_an_hour_of_retry(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, viva_parse_bench_open());
    CHECK(test, go_with(VIVA_OP_WALLETS, 0) != 0);
    answered = bench_answered_of(200);
    answered.retry_after_s = UINT32_MAX;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_OUTCALL_ANSWERED, &answered, sizeof answered, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->calls[0].retry_after_s, RETRY_MOST);
}

static void t_stored_records_of_other_calls_change_nothing(ctest_t *test) {
    outcall_result result;
    viva_pull_again again;
    outcall_done done;
    CHECK(test, walk_open());
    before = *bench_walk();
    memset(&result, 0, sizeof result);
    result.go_seq = UINT64_MAX;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_OUTCALL_RESULT, &result, sizeof result, true), EVTEST_OK);
    memset(&again, 0, sizeof again);
    again.operation = VIVA_OP_SALES;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_PULL_AGAIN, &again, sizeof again, true), EVTEST_OK);
    memset(&done, 0, sizeof done);
    done.call = BENCH_CALL + 1u;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_OUTCALL_DONE, &done, sizeof done, true), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_walk(), sizeof before, &before, sizeof before);
}

static void t_a_stored_range_of_another_operation_pulls_nothing(ctest_t *test) {
    CHECK(test, walk_open());
    image.current.operation = VIVA_OP_TOKEN;
    image.current.last_seq = UINT64_MAX;
    CHECK(test, save());
    CHECK_EQ_U64(test, viva_parse_bench_refusal(image.current.first_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, bench_step_outputs(), 0);
    image.current.operation = UINT16_MAX;
    CHECK(test, save());
    CHECK_EQ_U64(test, viva_parse_bench_refusal(image.current.first_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, bench_step_outputs(), 0);
}

static void t_a_config_past_its_limits_is_read_within_them(ctest_t *test) {
    static viva_parse_config config;
    viva_arg arg = bench_window_arg();
    bank_cardpay_sale sale;
    CHECK(test, viva_parse_bench_open());
    memset(&config, 0, sizeof config);
    for (uint32_t index = 0; index < VIVA_PARSE_TERMINALS_MAX; index++) config.terminals[index] = 16000002;
    config.terminal_count = UINT8_MAX;
    viva_parse_bench_set_config(&config);
    CHECK_EQ_U64(test, bench_parse(VIVA_OP_SALES, &arg, 200, fx_sales_page(1)).commands, 1);
    CHECK(test, bench_take(OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE, 0, &sale, sizeof sale));
    CHECK_EQ_U64(test, sale.flags, 0);
    config.start_set = 1;
    config.start_day = INT32_MIN;
    viva_parse_bench_set_config(&config);
    arg.from_utc = 0;
    CHECK(test, bench_parse(VIVA_OP_SALES, &arg, 200, fx_sales_page(1)).outcome == OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 1);
    config.start_day = INT32_MAX;
    viva_parse_bench_set_config(&config);
    CHECK(test, bench_parse(VIVA_OP_SALES, &arg, 200, fx_sales_page(1)).outcome == OUTCALL_OUTCOME_BAD_ANSWER);
    config.start_day = BANK_DAY_MAX;
    viva_parse_bench_set_config(&config);
    CHECK(test, bench_parse(VIVA_OP_SALES, &arg, 200, fx_sales_page(0)).outcome == OUTCALL_OUTCOME_OK);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    CHECK(test, walk_open());
    CHECK_EQ_U64(test, viva_parse_bench_tick(), EVTEST_OK);
    CHECK(test, bench_go(VIVA_OP_WALLETS, &arg) != 0);
    CHECK_EQ_U64(test, viva_parse_bench_refusal(bench_walk()->current.first_seq, BENCH_SYSTEM), EVTEST_OK);
    before = *bench_walk();
    CHECK_EQ_U64(test, evtest_kit_refold(viva_parse_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_walk(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("viva_parse_stored",
            {"a_stored_go_outside_the_parsed_operations_is_not_claimed",
             t_a_stored_go_outside_the_parsed_operations_is_not_claimed},
            {"a_stored_continuation_out_of_range_opens_no_walk",
             t_a_stored_continuation_out_of_range_opens_no_walk},
            {"a_continuation_unlike_its_call_ends_the_walk", t_a_continuation_unlike_its_call_ends_the_walk},
            {"the_slice_count_saturates", t_the_slice_count_saturates},
            {"the_thirteenth_slice_never_pauses", t_the_thirteenth_slice_never_pauses},
            {"a_resume_offset_that_misses_its_row_is_a_bad_answer",
             t_a_resume_offset_that_misses_its_row_is_a_bad_answer},
            {"stored_rows_or_phase_off_the_walk_end_it", t_stored_rows_or_phase_off_the_walk_end_it},
            {"a_stored_answer_holds_at_most_an_hour_of_retry", t_a_stored_answer_holds_at_most_an_hour_of_retry},
            {"stored_records_of_other_calls_change_nothing", t_stored_records_of_other_calls_change_nothing},
            {"a_stored_range_of_another_operation_pulls_nothing", t_a_stored_range_of_another_operation_pulls_nothing},
            {"a_config_past_its_limits_is_read_within_them", t_a_config_past_its_limits_is_read_within_them},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
