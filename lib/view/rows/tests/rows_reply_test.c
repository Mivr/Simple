#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { OVER_BYTES = ROWS_TAIL_MAX + 128, SPAN = 6 };

static unsigned char over_storage[OVER_BYTES];
static uint32_t fill_calls;
static uint32_t fill_growth;

typedef struct sized_subject {
    size_t literal_bytes;
    uint32_t numbers;
} sized_subject;

static void fill_sized(rows *builder, const void *subject) {
    const sized_subject *sized = subject;
    rows_begin(builder, 1);
    rows_literal(builder, rows_kit_repeat('s', sized->literal_bytes));
    for (uint32_t number = 0; number < sized->numbers; number++) rows_cents(builder, 2, -(int64_t)number);
}

static void fill_counted(rows *builder, const void *subject) {
    (void)subject;
    fill_calls++;
    rows_literal(builder, "counted");
}

static void fill_unsteady(rows *builder, const void *subject) {
    (void)subject;
    fill_calls++;
    rows_begin(builder, 1);
    rows_literal(builder, fill_calls > 1 && fill_growth > 0 ? "longer than measured" : "measured");
    if (fill_calls > 1 && fill_growth == 0) return;
    rows_unsigned(builder, 1, 7);
}

static void t_prepare_fills_the_fixed_part_and_returns_the_bytes(ctest_t *test) {
    sized_subject sized = {5, 2};
    rows_reply reply = {.fill = fill_sized, .subject = &sized, .is_error = 7};
    call_reply fixed = {.overflow = 9, .rows = 9};
    uint32_t bytes = rows_prepare(&reply, 0x1234567890ABCDEFu, &fixed);
    CHECK_EQ_U64(test, bytes, 3 + 3 + 5 + 2 * 10);
    CHECK_EQ_U64(test, fixed.conn, 0x1234567890ABCDEFu);
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_U64(test, fixed.overflow, 0);
    CHECK_EQ_U64(test, fixed.rows, 1);
    CHECK_EQ_U64(test, fixed.bytes, bytes);
}

static void t_a_reply_of_exactly_the_tail_maximum_is_not_an_overflow(ctest_t *test) {
    sized_subject sized = {ROWS_TAIL_MAX - SPAN, 0};
    const kit_answer *answer = kit_reply(fill_sized, &sized, 0);
    CHECK_EQ_U64(test, answer->prepared, ROWS_TAIL_MAX);
    CHECK_EQ_U64(test, answer->fixed.overflow, 0);
    CHECK(test, answer->agreed && answer->guards_kept);
    CHECK_EQ_U64(test, answer->rendered, ROWS_TOO_LONG);
}

static void t_a_reply_over_the_tail_maximum_is_flagged_and_has_no_tail(ctest_t *test) {
    sized_subject sized = {ROWS_TAIL_MAX - SPAN + 1, 0};
    const kit_answer *answer = kit_reply(fill_sized, &sized, 1);
    CHECK_EQ_U64(test, answer->prepared, 0);
    CHECK_EQ_U64(test, answer->fixed.overflow, 1);
    CHECK_EQ_U64(test, answer->fixed.bytes, 0);
    CHECK_EQ_U64(test, answer->fixed.rows, 0);
    CHECK_EQ_U64(test, answer->fixed.is_error, 1);
    CHECK_EQ_U64(test, answer->fixed.conn, kit_conn);
    CHECK(test, answer->guards_kept);
}

static void t_many_small_cells_overflow_like_one_long_one(ctest_t *test) {
    sized_subject sized = {0, (ROWS_TAIL_MAX - SPAN) / 10 + 1};
    const kit_answer *answer = kit_reply(fill_sized, &sized, 0);
    CHECK_EQ_U64(test, answer->fixed.overflow, 1);
    CHECK_EQ_U64(test, answer->prepared, 0);
}

static void t_prepare_without_a_reply_answers_with_the_overflow_flag(ctest_t *test) {
    call_reply fixed = {0};
    CHECK_EQ_U64(test, rows_prepare(NULL, 42, &fixed), 0);
    CHECK_EQ_U64(test, fixed.overflow, 1);
    CHECK_EQ_U64(test, fixed.conn, 42);
}

static void t_prepare_without_a_fixed_part_runs_nothing(ctest_t *test) {
    rows_reply reply = {.fill = fill_counted};
    fill_calls = 0;
    CHECK_EQ_U64(test, rows_prepare(&reply, 1, NULL), 0);
    CHECK_EQ_U64(test, fill_calls, 0);
}

static void t_a_reply_without_a_fill_is_empty_and_renders_nothing(ctest_t *test) {
    const kit_answer *answer = kit_reply(NULL, NULL, 0);
    CHECK_EQ_U64(test, answer->prepared, 0);
    CHECK_EQ_U64(test, answer->fixed.overflow, 0);
    CHECK_EQ_U64(test, answer->rendered, ROWS_RENDERED);
    CHECK_EQ_STR(test, answer->text, "");
}

static void t_the_measure_and_the_fill_agree_to_the_byte(ctest_t *test) {
    for (size_t literal = 0; literal < 40; literal += 3) {
        for (uint32_t numbers = 0; numbers < 5; numbers++) {
            sized_subject sized = {literal, numbers};
            const kit_answer *answer = kit_reply(fill_sized, &sized, 0);
            CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
            CHECK_EQ_U64(test, answer->prepared, SPAN + literal + 10u * numbers);
        }
    }
}

static void t_a_fill_that_writes_more_than_measured_zeroes_the_tail(ctest_t *test) {
    rows_reply reply = {.fill = fill_unsteady};
    call_reply fixed = {0};
    uint32_t bytes;
    fill_calls = 0;
    fill_growth = 1;
    bytes = rows_prepare(&reply, 1, &fixed);
    memset(over_storage, KIT_GUARD, sizeof over_storage);
    rows_fill(&reply, over_storage, bytes);
    for (uint32_t position = 0; position < bytes; position++) CHECK_EQ_U64(test, over_storage[position], 0);
    CHECK_EQ_U64(test, over_storage[bytes], KIT_GUARD);
    CHECK_EQ_U64(test, kit_render(over_storage, bytes), ROWS_MALFORMED);
}

static void t_a_fill_that_writes_less_than_measured_zeroes_the_tail(ctest_t *test) {
    rows_reply reply = {.fill = fill_unsteady};
    call_reply fixed = {0};
    uint32_t bytes;
    fill_calls = 0;
    fill_growth = 0;
    bytes = rows_prepare(&reply, 1, &fixed);
    memset(over_storage, KIT_GUARD, sizeof over_storage);
    rows_fill(&reply, over_storage, bytes);
    for (uint32_t position = 0; position < bytes; position++) CHECK_EQ_U64(test, over_storage[position], 0);
    CHECK_EQ_U64(test, over_storage[bytes], KIT_GUARD);
    CHECK_EQ_U64(test, kit_render(over_storage, bytes), ROWS_MALFORMED);
}

static void t_fill_into_nothing_does_nothing(ctest_t *test) {
    rows_reply reply = {.fill = fill_counted};
    fill_calls = 0;
    memset(over_storage, KIT_GUARD, sizeof over_storage);
    rows_fill(&reply, NULL, 10);
    rows_fill(&reply, over_storage, 0);
    CHECK_EQ_U64(test, fill_calls, 0);
    CHECK_EQ_U64(test, over_storage[0], KIT_GUARD);
}

static void t_fill_above_the_tail_maximum_zeroes_and_runs_nothing(ctest_t *test) {
    rows_reply reply = {.fill = fill_counted};
    fill_calls = 0;
    memset(over_storage, KIT_GUARD, sizeof over_storage);
    rows_fill(&reply, over_storage, ROWS_TAIL_MAX + 1);
    CHECK_EQ_U64(test, fill_calls, 0);
    CHECK_EQ_U64(test, over_storage[ROWS_TAIL_MAX], 0);
    CHECK_EQ_U64(test, over_storage[ROWS_TAIL_MAX + 1], KIT_GUARD);
    memset(over_storage, KIT_GUARD, sizeof over_storage);
    rows_fill(NULL, over_storage, 4);
    CHECK_EQ_U64(test, over_storage[3], 0);
    CHECK_EQ_U64(test, over_storage[4], KIT_GUARD);
}

CTEST_SUITE("rows_reply",
            {"prepare_fills_the_fixed_part_and_returns_the_bytes",
             t_prepare_fills_the_fixed_part_and_returns_the_bytes},
            {"a_reply_of_exactly_the_tail_maximum_is_not_an_overflow",
             t_a_reply_of_exactly_the_tail_maximum_is_not_an_overflow},
            {"a_reply_over_the_tail_maximum_is_flagged_and_has_no_tail",
             t_a_reply_over_the_tail_maximum_is_flagged_and_has_no_tail},
            {"many_small_cells_overflow_like_one_long_one", t_many_small_cells_overflow_like_one_long_one},
            {"prepare_without_a_reply_answers_with_the_overflow_flag",
             t_prepare_without_a_reply_answers_with_the_overflow_flag},
            {"prepare_without_a_fixed_part_runs_nothing", t_prepare_without_a_fixed_part_runs_nothing},
            {"a_reply_without_a_fill_is_empty_and_renders_nothing",
             t_a_reply_without_a_fill_is_empty_and_renders_nothing},
            {"the_measure_and_the_fill_agree_to_the_byte", t_the_measure_and_the_fill_agree_to_the_byte},
            {"a_fill_that_writes_more_than_measured_zeroes_the_tail",
             t_a_fill_that_writes_more_than_measured_zeroes_the_tail},
            {"a_fill_that_writes_less_than_measured_zeroes_the_tail",
             t_a_fill_that_writes_less_than_measured_zeroes_the_tail},
            {"fill_into_nothing_does_nothing", t_fill_into_nothing_does_nothing},
            {"fill_above_the_tail_maximum_zeroes_and_runs_nothing",
             t_fill_above_the_tail_maximum_zeroes_and_runs_nothing})
