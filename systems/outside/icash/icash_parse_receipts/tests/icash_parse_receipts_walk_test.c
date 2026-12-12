#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

enum { FULL_PAGE = 100, FIRST_ID = 201, LONGEST_WALK = 832 };

static uint64_t walk_go;
static icash_parse_receipts_receipts before;

static bool first_slice(uint16_t operation, const char *json) {
    icash_arg arg = receipts_bench_arg();
    outcall_answered answered;
    if (!receipts_bench_reset()) return false;
    walk_go = receipts_bench_go(operation, &arg);
    answered = receipts_bench_answered(walk_go);
    return walk_go != 0 && receipts_bench_answer_blob(&answered, json) == EVTEST_OK;
}

static bool open_walk(uint32_t rows) {
    char total[16];
    snprintf(total, sizeof total, "%u", (unsigned)rows);
    return first_slice(ICASH_OP_OPEN, bench_open_page(FIRST_ID, rows, total));
}

static bool next_is(uint32_t rows) {
    icash_parse_next next;
    return receipts_bench_output(ICASH_PARSE_NEXT, &next, sizeof next) && next.rows == rows && next.go_seq == walk_go &&
           next.operation == ICASH_OP_OPEN && next.phase == ICASH_PARSE_RECEIPTS_PHASE_TOTAL;
}

static bool puts_as_one_pass(uint32_t rows) {
    bool same = receipts_bench_count_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT) == rows;
    for (uint32_t index = 0; index < rows; index++) {
        money_sales_receipt expected = receipts_bench_receipt(FIRST_ID + index, BENCH_EVENING - 1200,
                                                     (bench_sort){MONEY_RECEIPT_OPEN, MONEY_RECEIPT_SALE, MONEY_REG_BAR});
        expected.other_cents = 400;
        same = bench_nth_is(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, index, &expected, sizeof expected) && same;
    }
    return same;
}

static bool listed_as_one_pass(uint32_t rows) {
    uint32_t chunks = rows == 0 ? 1u : (rows + ICASH_LISTED_IDS - 1u) / ICASH_LISTED_IDS;
    bool same = receipts_bench_count_of(ICASH_LISTED) == chunks;
    for (uint32_t chunk = 0; chunk < chunks; chunk++) {
        uint32_t first = FIRST_ID + chunk * ICASH_LISTED_IDS, left = rows - chunk * ICASH_LISTED_IDS;
        uint8_t count = (uint8_t)(left < ICASH_LISTED_IDS ? left : ICASH_LISTED_IDS);
        uint8_t flags = chunk + 1u == chunks ? ICASH_LISTED_END : 0;
        icash_listed expected = receipts_bench_listed((bench_chunk){ICASH_LISTING_OPEN, chunk == 0 ? 0 : first - 1u, flags}, first, count);
        same = bench_nth_is(ICASH_LISTED, chunk, &expected, sizeof expected) && same;
    }
    return same;
}

static void t_a_page_of_100_open_receipts_takes_two_steps(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, open_walk(FULL_PAGE));
    CHECK(test, next_is(64));
    CHECK_EQ_U64(test, receipts_bench_count_of(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT), 64);
    CHECK_EQ_U64(test, receipts_bench_count_of(ICASH_LISTED), 4);
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 1);
    parsed = receipts_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, 2);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.rows, FULL_PAGE);
    CHECK_EQ_U64(test, parsed.done.put, FULL_PAGE);
    CHECK_EQ_U64(test, parsed.done.last_id, FIRST_ID + FULL_PAGE - 1u);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(test, parsed.commands, 107);
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 0);
}

static void t_same_records_as_one_pass(ctest_t *test) {
    static const uint32_t pages[] = {FULL_PAGE, 64, 65, 129, 5, 0};
    for (uint32_t index = 0; index < sizeof pages / sizeof pages[0]; index++) {
        bench_parsed parsed;
        CHECK(test, open_walk(pages[index]));
        parsed = receipts_bench_walk();
        CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
        CHECK(test, puts_as_one_pass(pages[index]));
        CHECK(test, listed_as_one_pass(pages[index]));
        CHECK_EQ_U64(test, parsed.commands, receipts_bench_count());
        CHECK_EQ_U64(test, parsed.done.put, pages[index]);
    }
}

static void t_the_page_is_read_through_one_window_per_call(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, open_walk(300));
    parsed = receipts_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, 5);
    CHECK_EQ_U64(test, receipts_bench_blob_reads(), 5);
    CHECK_EQ_U64(test, receipts_bench_blob_reads_most(), 1);
}

static void t_a_walk_open_at_a_restart_is_dropped(ctest_t *test) {
    outcall_answered answered = receipts_bench_answered(0);
    CHECK(test, open_walk(FULL_PAGE));
    CHECK_EQ_U64(test, evtest_kit_start(receipts_bench_kit(), 2, receipts_bench_now() * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 0);
    CHECK_EQ_U64(test, bench_receipts()->last.used, 1);
    receipts_bench_clear();
    CHECK_EQ_U64(test, receipts_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
    answered.go_seq = walk_go;
    CHECK_EQ_U64(test, receipts_bench_answer_blob(&answered, bench_open_page(FIRST_ID, 3, "3")), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
}

static bool failed_read(void) {
    outcall_result result;
    icash_done done;
    if (!receipts_bench_output(ICASH_OUTCALL_RESULT, &result, sizeof result)) return false;
    memcpy(&done, result.done_arg, sizeof done);
    return result.outcome == OUTCALL_OUTCOME_BAD_ANSWER && result.exchanged == 1 &&
           done.answer == ICASH_ANSWER_MALFORMED && result.go_seq == walk_go;
}

static void t_a_missing_blob_ends_the_walk_as_a_failed_read(ctest_t *test) {
    uint16_t kinds[] = {ICASH_PARSE_SLICE, ICASH_OUTCALL_RESULT};
    CHECK(test, open_walk(FULL_PAGE));
    receipts_bench_blob_missing(true);
    receipts_bench_clear();
    CHECK_EQ_U64(test, receipts_bench_tick(), EVTEST_OK);
    CHECK(test, receipts_bench_step_outputs(kinds, 2));
    CHECK(test, failed_read());
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 0);
    CHECK(test, receipts_bench_reset());
    walk_go = receipts_bench_go(ICASH_OP_DELETED, &(icash_arg){0});
    receipts_bench_blob_missing(true);
    CHECK_EQ_U64(test, receipts_bench_answer_blob(&(outcall_answered){.go_seq = walk_go, .status = 200, .exchanged = 1}, "{}"),
                 EVTEST_OK);
    CHECK(test, failed_read());
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, open_walk(200));
    CHECK_EQ_U64(test, receipts_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_receipts()->walk.rows, 128);
    before = *bench_receipts();
    CHECK_EQ_U64(test, before.wake_s, 1);
    before.wake_s = 0;
    receipts_bench_refusing(true);
    CHECK_EQ_U64(test, receipts_bench_tick(), EVTEST_REFUSED);
    CHECK(test, memcmp(bench_receipts(), &before, sizeof before) == 0);
    receipts_bench_refusing(false);
    parsed = receipts_bench_walk();
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, puts_as_one_pass(200));
    CHECK(test, listed_as_one_pass(200));
}

static void t_a_refused_first_slice_leaves_no_walk(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    outcall_answered answered;
    CHECK(test, receipts_bench_reset());
    walk_go = receipts_bench_go(ICASH_OP_OPEN, &arg);
    answered = receipts_bench_answered(walk_go);
    receipts_bench_refusing(true);
    CHECK_EQ_U64(test, receipts_bench_answer_blob(&answered, bench_open_page(FIRST_ID, FULL_PAGE, "100")), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 0);
    receipts_bench_refusing(false);
    CHECK_EQ_U64(test, receipts_bench_answer_blob(&answered, bench_open_page(FIRST_ID, FULL_PAGE, "100")), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_walk().outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, puts_as_one_pass(FULL_PAGE));
}

static void t_a_page_past_thirteen_slices_is_malformed(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, open_walk(LONGEST_WALK));
    parsed = receipts_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, ICASH_PARSE_RECEIPTS_SLICES_MAX);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.rows, LONGEST_WALK);
    CHECK(test, open_walk(LONGEST_WALK + 1u));
    parsed = receipts_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, ICASH_PARSE_RECEIPTS_SLICES_MAX);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_MALFORMED);
}

static void t_a_slice_not_of_the_open_walk_is_not_read(ctest_t *test) {
    icash_parse_slice slice;
    evtest_event event = {.kind = ICASH_PARSE_SLICE, .len = sizeof slice, .payload = &slice};
    CHECK(test, open_walk(FULL_PAGE));
    memset(&slice, 0, sizeof slice);
    slice.go_seq = walk_go;
    memcpy(slice.hash, bench_receipts()->walk.hash, sizeof slice.hash);
    slice.offset = bench_receipts()->walk.offset + 1u;
    slice.rows = bench_receipts()->walk.rows;
    slice.phase = bench_receipts()->walk.phase;
    CHECK_EQ_U64(test, evtest_kit_deliver(receipts_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&receipts_bench_kit()->bench), 0);
    slice.offset = bench_receipts()->walk.offset;
    slice.go_seq = walk_go + 1u;
    CHECK_EQ_U64(test, evtest_kit_deliver(receipts_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&receipts_bench_kit()->bench), 0);
    slice.go_seq = walk_go;
    CHECK_EQ_U64(test, evtest_kit_deliver(receipts_bench_kit(), &event), EVTEST_OK);
    CHECK(test, evtest_output_count(&receipts_bench_kit()->bench) > 0);
}

CTEST_SUITE("icash_parse_receipts_walk",
            {"a_page_of_100_open_receipts_takes_two_steps", t_a_page_of_100_open_receipts_takes_two_steps},
            {"same_records_as_one_pass", t_same_records_as_one_pass},
            {"the_page_is_read_through_one_window_per_call", t_the_page_is_read_through_one_window_per_call},
            {"a_walk_open_at_a_restart_is_dropped", t_a_walk_open_at_a_restart_is_dropped},
            {"a_missing_blob_ends_the_walk_as_a_failed_read", t_a_missing_blob_ends_the_walk_as_a_failed_read},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_first_slice_leaves_no_walk", t_a_refused_first_slice_leaves_no_walk},
            {"a_page_past_thirteen_slices_is_malformed", t_a_page_past_thirteen_slices_is_malformed},
            {"a_slice_not_of_the_open_walk_is_not_read", t_a_slice_not_of_the_open_walk_is_not_read})
