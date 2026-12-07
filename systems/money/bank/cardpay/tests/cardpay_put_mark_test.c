#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/cardpay/tests/cardpay_direct.h"

enum { NIGHT = BENCH_NIGHT };

static money_bank_bank image;

static void t_a_mark_outside_the_valid_range_is_refused_bad_time(ctest_t *test) {
    int64_t last_end = cardpay_bench_start(BANK_DAY_MAX + 1);
    bank_cardpay_rejected rejected;
    uint8_t zero[BANK_ID_BYTES] = {0};
    CHECK(test, cardpay_bench_open());
    CHECK(test, cardpay_bench_refused_with(bench_put_mark(0), BANK_CARDPAY_REJECT_BAD_TIME));
    CHECK(test, cardpay_bench_refused_with(bench_put_mark(-1), BANK_CARDPAY_REJECT_BAD_TIME));
    CHECK(test, cardpay_bench_refused_with(bench_put_mark(last_end), BANK_CARDPAY_REJECT_BAD_TIME));
    rejected = cardpay_bench_rejected();
    CHECK_EQ_MEM(test, rejected.sale, sizeof rejected.sale, zero, sizeof zero);
    CHECK_EQ_I64(test, rejected.night, 0);
    CHECK_EQ_U64(test, rejected.command, BANK_CARDPAY_COMMAND_PUT_TAKEN_UP_TO);
    CHECK_EQ_U64(test, bench_put_mark(last_end - 1), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_TAKEN_UP_TO);
}

static void t_extreme_marks_are_refused_bad_time(ctest_t *test) {
    CHECK(test, cardpay_bench_open());
    CHECK(test, cardpay_bench_refused_with(bench_put_mark(INT64_MIN), BANK_CARDPAY_REJECT_BAD_TIME));
    CHECK(test, cardpay_bench_refused_with(bench_put_mark(INT64_MAX), BANK_CARDPAY_REJECT_BAD_TIME));
    CHECK_EQ_U64(test, cardpay_bench_bank()->n_rejected, 2);
    CHECK_EQ_I64(test, cardpay_bench_bank()->taken_up_to_utc, 0);
}

static void t_a_mark_needs_600_seconds_within_one_night(ctest_t *test) {
    int64_t first = bench_evening(NIGHT);
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, bench_put_mark(first), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_TAKEN_UP_TO);
    CHECK_EQ_U64(test, bench_put_mark(first), 0);
    CHECK_EQ_U64(test, bench_put_mark(first - 3600), 0);
    CHECK_EQ_U64(test, bench_put_mark(first + CARDPAY_TAKEN_STEP_S - 1), 0);
    CHECK_EQ_U64(test, bench_put_mark(first + CARDPAY_TAKEN_STEP_S), 1);
    CHECK_EQ_I64(test, money_bank_taken_up_to(cardpay_bench_bank()), first + CARDPAY_TAKEN_STEP_S);
}

static void t_a_mark_crossing_the_night_boundary_is_taken_at_once(ctest_t *test) {
    int64_t boundary = cardpay_bench_start(NIGHT + 1);
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, bench_put_mark(boundary - 60), 1);
    CHECK(test, !money_bank_night_final(cardpay_bench_bank(), NIGHT));
    CHECK_EQ_U64(test, bench_put_mark(boundary), 1);
    CHECK(test, money_bank_night_final(cardpay_bench_bank(), NIGHT));
    CHECK_EQ_U64(test, bench_put_mark(boundary + 1), 0);
}

static void t_a_first_mark_is_measured_from_zero_as_before(ctest_t *test) {
    CHECK(test, cardpay_bench_open());
    CHECK_EQ_U64(test, bench_put_mark(1), 0);
    CHECK_EQ_U64(test, bench_put_mark(CARDPAY_TAKEN_STEP_S - 1), 0);
    CHECK_EQ_U64(test, bench_put_mark(CARDPAY_TAKEN_STEP_S), 1);
    CHECK_EQ_I64(test, money_bank_taken_up_to(cardpay_bench_bank()), CARDPAY_TAKEN_STEP_S);
}

static void t_the_mark_handler_reads_the_stored_mark_only(ctest_t *test) {
    int64_t first = bench_evening(NIGHT);
    bank_cardpay_mark mark = {.up_to_utc = first + 10};
    direct_reset();
    CHECK(test, cardpay_direct_mark(first));
    CHECK_EQ_U64(test, cardpay_direct_run(BANK_CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark, direct_bank())->reserves, 0);
    mark.up_to_utc = first + CARDPAY_TAKEN_STEP_S;
    CHECK_EQ_U64(test, cardpay_direct_run(BANK_CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark, direct_bank())->commits, 1);
    CHECK_EQ_U64(test, cardpay_direct_run(BANK_CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark, NULL)->reserves, 0);
}

static void t_a_mark_after_a_stored_mark_at_the_bottom_is_taken(ctest_t *test) {
    CHECK(test, cardpay_bench_open());
    memset(&image, 0, sizeof image);
    image.taken_up_to_utc = INT64_MIN;
    CHECK(test, cardpay_bench_preset(&image));
    CHECK_EQ_U64(test, bench_put_mark(1), 1);
    CHECK_EQ_U64(test, cardpay_bench_kind(0), BANK_CARDPAY_TAKEN_UP_TO);
    image.taken_up_to_utc = -CARDPAY_TAKEN_STEP_S;
    CHECK(test, cardpay_bench_preset(&image));
    CHECK_EQ_U64(test, bench_put_mark(1), 1);
}

static void t_a_mark_below_a_stored_mark_at_the_top_adds_nothing(ctest_t *test) {
    CHECK(test, cardpay_bench_open());
    memset(&image, 0, sizeof image);
    image.taken_up_to_utc = INT64_MAX;
    CHECK(test, cardpay_bench_preset(&image));
    CHECK_EQ_U64(test, bench_put_mark(cardpay_bench_start(BANK_DAY_MAX + 1) - 1), 0);
    CHECK_EQ_I64(test, cardpay_bench_bank()->taken_up_to_utc, INT64_MAX);
}

CTEST_SUITE("cardpay_put_mark",
    {"a_mark_outside_the_valid_range_is_refused_bad_time", t_a_mark_outside_the_valid_range_is_refused_bad_time},
    {"extreme_marks_are_refused_bad_time", t_extreme_marks_are_refused_bad_time},
    {"a_mark_needs_600_seconds_within_one_night", t_a_mark_needs_600_seconds_within_one_night},
    {"a_mark_crossing_the_night_boundary_is_taken_at_once", t_a_mark_crossing_the_night_boundary_is_taken_at_once},
    {"a_first_mark_is_measured_from_zero_as_before", t_a_first_mark_is_measured_from_zero_as_before},
    {"the_mark_handler_reads_the_stored_mark_only", t_the_mark_handler_reads_the_stored_mark_only},
    {"a_mark_after_a_stored_mark_at_the_bottom_is_taken", t_a_mark_after_a_stored_mark_at_the_bottom_is_taken},
    {"a_mark_below_a_stored_mark_at_the_top_adds_nothing", t_a_mark_below_a_stored_mark_at_the_top_adds_nothing})
