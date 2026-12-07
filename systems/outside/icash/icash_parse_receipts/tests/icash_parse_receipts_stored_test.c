#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

enum { LONG_PAGE = 200, FIRST_ID = 201 };

static icash_parse_receipts_receipts image;
static icash_parse_receipts_receipts expected;
static icash_parse_receipts_receipts before;

static bool walk_open(void) {
    icash_arg arg = receipts_bench_arg();
    outcall_answered answered;
    uint64_t go_seq;
    if (!receipts_bench_reset()) return false;
    go_seq = receipts_bench_go(ICASH_OP_OPEN, &arg);
    answered = receipts_bench_answered(go_seq);
    if (go_seq == 0 || receipts_bench_answer_blob(&answered, bench_open_page(FIRST_ID, LONG_PAGE, "200")) != EVTEST_OK) {
        return false;
    }
    image = *bench_receipts();
    return true;
}

static bool save(void) {
    return evtest_kit_preset(receipts_bench_kit(), "icash.receipts", &image, sizeof image) == EVTEST_OK;
}

static bool walk_failed(void) {
    outcall_result result;
    icash_done done;
    if (receipts_bench_find(ICASH_PARSE_NEXT, 0) != BENCH_NO_INDEX) return false;
    if (!receipts_bench_output(ICASH_OUTCALL_RESULT, &result, sizeof result)) return false;
    memcpy(&done, result.done_arg, sizeof done);
    return result.outcome == OUTCALL_OUTCOME_BAD_ANSWER && done.answer == ICASH_ANSWER_MALFORMED;
}

static bool saved_tick_fails(void) {
    if (!save()) return false;
    receipts_bench_clear();
    return receipts_bench_tick() == EVTEST_OK && walk_failed();
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    CHECK(test, receipts_bench_reset());
    memset(&image, 0, sizeof image);
    for (uint32_t index = 0; index < ICASH_PARSE_RECEIPTS_GOS; index++) {
        image.gos[index].go_seq = 1000u + index;
        image.gos[index].used = 1;
        image.gos[index].operation = ICASH_OP_RECEIPT;
    }
    image.go_next = UINT32_MAX;
    CHECK(test, save());
    expected = image;
    CHECK(test, receipts_bench_go(ICASH_OP_DELETED, &arg) != 0);
    CHECK_EQ_U64(test, bench_receipts()->go_next, 0);
    CHECK_EQ_U64(test, bench_receipts()->gos[3].operation, ICASH_OP_DELETED);
    expected.gos[3] = bench_receipts()->gos[3];
    expected.go_next = 0;
    CHECK(test, memcmp(bench_receipts(), &expected, sizeof expected) == 0);
}

static void t_slices_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    icash_parse_next next;
    evtest_event event = {.kind = ICASH_PARSE_NEXT, .len = sizeof next, .payload = &next, .stored = true};
    CHECK(test, walk_open());
    image.walk.slices = UINT32_MAX;
    CHECK(test, saved_tick_fails());
    CHECK(test, walk_open());
    image.walk.slices = UINT32_MAX;
    CHECK(test, save());
    memset(&next, 0, sizeof next);
    next.go_seq = image.walk.go_seq;
    next.operation = ICASH_OP_OPEN;
    CHECK_EQ_U64(test, evtest_kit_fold(receipts_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, bench_receipts()->walk.slices, UINT32_MAX);
}

static void t_rows_on_a_stored_walk_past_its_offset_is_refused(ctest_t *test) {
    CHECK(test, walk_open());
    image.walk.rows = image.walk.offset;
    CHECK(test, saved_tick_fails());
    CHECK(test, walk_open());
    image.walk.rows = 0;
    CHECK(test, saved_tick_fails());
    CHECK(test, walk_open());
    image.walk.rows = ICASH_WALK_BYTES_MAX;
    CHECK(test, saved_tick_fails());
}

static void t_an_offset_not_at_a_row_is_refused(ctest_t *test) {
    CHECK(test, walk_open());
    image.walk.offset += 1u;
    CHECK(test, saved_tick_fails());
    CHECK(test, walk_open());
    image.walk.offset -= 1u;
    CHECK(test, saved_tick_fails());
    CHECK(test, walk_open());
    image.walk.offset = 3;
    CHECK(test, saved_tick_fails());
    CHECK(test, walk_open());
    image.walk.offset = ICASH_WALK_BYTES_MAX;
    CHECK(test, saved_tick_fails());
}

static void t_a_stored_walk_past_the_record_ranges_asks_no_slice(ctest_t *test) {
    CHECK(test, walk_open());
    image.walk.offset = ICASH_WALK_BYTES_MAX + 1u;
    CHECK(test, save());
    receipts_bench_clear();
    CHECK_EQ_U64(test, receipts_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
    image.walk.offset = 0;
    image.walk.rows = ICASH_WALK_BYTES_MAX + 1u;
    CHECK(test, save());
    CHECK_EQ_U64(test, receipts_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
    image.walk.rows = 0;
    image.walk.phase = ICASH_WALK_PHASE_MAX + 1u;
    CHECK(test, save());
    CHECK_EQ_U64(test, receipts_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
}

static void t_a_stored_walk_of_another_operation_is_not_read(ctest_t *test) {
    static const uint16_t others[] = {ICASH_OP_RECEIPT, ICASH_OP_ITEMS, ICASH_OP_LOGIN, 0xFFFF};
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, walk_open());
        image.walk.operation = others[index];
        CHECK(test, saved_tick_fails());
    }
}

static void t_stored_tills_past_their_arrays_are_read_within_them(ctest_t *test) {
    icash_parse_receipts_tills tills = bench_default_tills();
    icash_arg arg = receipts_bench_arg();
    bench_parsed parsed;
    money_sales_receipt put;
    CHECK(test, receipts_bench_reset());
    tills.door_count = 0xFF;
    tills.bar_count = 0xFF;
    tills.tip_count = 0xFF;
    tills.tip_bytes[0] = 0xFF;
    bench_set_tills(&tills);
    parsed = receipts_bench_parse(ICASH_OP_OPEN, &arg, bench_open_page(FIRST_ID, 1, "1"));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, receipts_bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put));
    CHECK_EQ_U64(test, put.reg, MONEY_REG_BAR);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    CHECK(test, walk_open());
    CHECK_EQ_U64(test, receipts_bench_tick(), EVTEST_OK);
    CHECK(test, receipts_bench_go(ICASH_OP_RECEIPT, &arg) != 0);
    CHECK_EQ_U64(test, receipts_bench_refused(bench_receipts()->current.low_seq, BENCH_SYSTEM), EVTEST_OK);
    before = *bench_receipts();
    CHECK_EQ_U64(test, evtest_kit_refold(receipts_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(bench_receipts(), &before, sizeof before) == 0);
}

CTEST_SUITE("icash_parse_receipts_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"slices_on_a_stored_count_past_the_limit_is_refused", t_slices_on_a_stored_count_past_the_limit_is_refused},
            {"rows_on_a_stored_walk_past_its_offset_is_refused", t_rows_on_a_stored_walk_past_its_offset_is_refused},
            {"an_offset_not_at_a_row_is_refused", t_an_offset_not_at_a_row_is_refused},
            {"a_stored_walk_past_the_record_ranges_asks_no_slice", t_a_stored_walk_past_the_record_ranges_asks_no_slice},
            {"a_stored_walk_of_another_operation_is_not_read", t_a_stored_walk_of_another_operation_is_not_read},
            {"stored_tills_past_their_arrays_are_read_within_them",
             t_stored_tills_past_their_arrays_are_read_within_them},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
