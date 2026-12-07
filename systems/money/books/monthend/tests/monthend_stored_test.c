#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static monthend_months preset;
static monthend_months before;

static direct_sink sink;

static int32_t october(void) {
    return world_month("2026-10");
}

static void fill_full(void) {
    int32_t month = world_month("2000-01");
    memset(&preset, 0, sizeof preset);
    for (uint32_t index = 0; index < MONTHEND_MONTHS_CAP; index++) {
        preset.months[index].month_day = month;
        preset.months[index].state = MONTHEND_STATE_OPEN;
        month = eutime_month_next(month);
    }
    for (uint32_t index = 0; index < MONTHEND_MARKS_CAP; index++) {
        preset.marks[index].month_day = world_month("2000-01");
        preset.marks[index].item = BOOKS_ITEM_STATEMENTS;
        preset.marks[index].action = BOOKS_MARK_WAIVE;
        preset.marks[index].subject = (uint8_t)(index % 256u);
        preset.marks[index].report = (uint8_t)(index / 256u);
    }
    for (uint32_t index = 0; index < MONTHEND_CLASSES_CAP; index++) world_eik_of(index, preset.classes[index].eik);
    preset.n_months = MONTHEND_MONTHS_CAP;
    preset.n_marks = MONTHEND_MARKS_CAP;
    preset.n_classes = MONTHEND_CLASSES_CAP;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    world_close closing = world_closing(october());
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "Full");
    books_monthend_marked fact = world_marked(&mark);
    books_monthend_class_set entry = {.supplier_class = BOOKS_CLASS_RENT, .person = WORLD_PERSON};
    CHECK(test, monthend_bench_open());
    fill_full();
    CHECK(test, monthend_bench_preset(&preset));
    memcpy(entry.eik, world_eik_long, 13);
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_CLOSED, &closing.fact, sizeof closing.fact, closing.seconds));
    closing.fact.month_day = INT32_MAX;
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_CLOSED, &closing.fact, sizeof closing.fact, closing.seconds));
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_MARKED, &fact, sizeof fact, mark.seconds));
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_CLASS_SET, &entry, sizeof entry, mark.seconds));
    preset.n_rejected = 4;
    CHECK_EQ_MEM(test, bench_months(), sizeof preset, &preset, sizeof preset);
}

static void t_mark_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "Past the limit");
    world_class entry = world_class_of(world_eik_long, BOOKS_CLASS_RENT);
    world_close closing = world_closing(october());
    CHECK(test, monthend_bench_open());
    memset(&preset, 0, sizeof preset);
    preset.n_marks = UINT32_MAX;
    preset.n_classes = UINT32_MAX;
    preset.n_months = MONTHEND_MONTHS_CAP + 1u;
    preset.months[0].month_day = INT32_MIN;
    CHECK(test, monthend_bench_preset(&preset));
    CHECK_EQ_U64(test, world_mark_outcome(&mark), BOOKS_MONTHEND_REJECT_FULL);
    CHECK_EQ_U64(test, world_class_outcome(&entry), BOOKS_MONTHEND_REJECT_FULL);
    CHECK_EQ_U64(test, world_close_outcome(&closing), BOOKS_MONTHEND_REJECT_FULL);
    CHECK_EQ_U64(test, bench_months()->n_marks, UINT32_MAX);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 3);
}

static void t_close_and_reopen_counts_saturate_at_255(ctest_t *test) {
    world_close closing = world_closing(october());
    world_reopen reopen = world_reopening(october(), "Again");
    CHECK(test, monthend_bench_open());
    memset(&preset, 0, sizeof preset);
    preset.months[0] = (monthend_month_row){.month_day = october(), .state = MONTHEND_STATE_OPEN, .closes = 255,
                                            .reopens = 255};
    preset.n_months = 1;
    CHECK(test, monthend_bench_preset(&preset));
    CHECK_EQ_U64(test, world_close_outcome(&closing), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, world_reopen_outcome(&reopen), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, monthend_month_of(bench_months(), october())->closes, 255);
    CHECK_EQ_U64(test, monthend_month_of(bench_months(), october())->reopens, 255);
}

static void t_the_rejected_count_saturates(ctest_t *test) {
    books_monthend_rejected rejected = monthend_rejected_of(BOOKS_REQUEST_MONTHEND_CLOSE, october(), 1, 0);
    CHECK(test, monthend_bench_open());
    memset(&preset, 0, sizeof preset);
    preset.n_rejected = UINT32_MAX;
    CHECK(test, monthend_bench_preset(&preset));
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_REJECTED, &rejected, sizeof rejected, 1));
    CHECK_EQ_U64(test, bench_months()->n_rejected, UINT32_MAX);
}

static void t_stored_facts_with_extreme_fields_are_counted_not_applied(ctest_t *test) {
    world_close closing = world_closing(october());
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "Extreme");
    books_monthend_marked fact = world_marked(&mark);
    CHECK(test, monthend_bench_open());
    fact.month_day = INT32_MIN;
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_MARKED, &fact, sizeof fact, mark.seconds));
    fact.month_day = october();
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_MARKED, &fact, sizeof fact, INT64_MAX / BENCH_MICROS));
    closing.fact.figures.bank_net_cents = INT64_MIN;
    closing.fact.person = UINT32_MAX;
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_CLOSED, &closing.fact, sizeof closing.fact, closing.seconds));
    closing.fact.month_day = INT32_MIN;
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_CLOSED, &closing.fact, sizeof closing.fact, closing.seconds));
    CHECK_EQ_U64(test, bench_months()->n_marks, 0);
    CHECK_EQ_I64(test, monthend_month_of(bench_months(), october())->figures.bank_net_cents, INT64_MIN);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 3);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "Refold");
    world_class entry = world_class_of(world_eik_short, BOOKS_CLASS_FEES);
    CHECK(test, monthend_bench_open());
    CHECK_EQ_U64(test, world_mark_outcome(&mark), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, world_class_outcome(&entry), BENCH_ACCEPTED);
    CHECK(test, world_close_month(october()));
    memcpy(&before, bench_months(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(monthend_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_months(), sizeof before, &before, sizeof before);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    world_mark later = world_waiver(october(), BOOKS_ITEM_CASH, 0, "Later");
    world_mark older = world_waiver(october(), BOOKS_ITEM_SHIFTS, 0, "Older");
    CHECK(test, monthend_bench_open());
    older.seconds = later.seconds - 3 * WORLD_DAY_S;
    CHECK_EQ_U64(test, world_mark_outcome(&later), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, world_mark_outcome(&older), BENCH_ACCEPTED);
    CHECK_EQ_I64(test, world_held(october(), BOOKS_ITEM_SHIFTS, 0, 0)->decided_utc, older.seconds);
    older.seconds = world_local_utc(world_day_of(october(), 31), WORLD_NOON_S);
    world_set_note(&older, "Within the month");
    CHECK_EQ_U64(test, world_mark_outcome(&older), BENCH_ACCEPTED);
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "Unknown time");
    books_monthend_marked fact = world_marked(&mark);
    bench_request request = {.kind = BOOKS_MONTHEND_CONFIRM, .length = sizeof mark.request, .payload = &mark.request};
    evtest_event event = {.kind = BOOKS_MONTHEND_MARKED, .len = sizeof fact, .payload = &fact, .time_us = INT64_MIN,
                          .stored = true};
    world_close closing = world_closing(october());
    CHECK(test, monthend_bench_open());
    monthend_bench_direct(&request, bench_months(), INT64_MIN, &sink);
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, sink.kinds[0], BOOKS_MONTHEND_REJECTED);
    CHECK_EQ_U64(test, sink.bytes[0][offsetof(books_monthend_rejected, reason)], BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_I64(test, evtest_kit_fold(monthend_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, bench_months()->n_marks, 0);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 1);
    CHECK_EQ_U64(test, monthend_close_check(bench_months(), &closing.fact, 0), BOOKS_MONTHEND_REJECT_BAD_FIELD);
}

static void t_checks_refuse_missing_arguments(ctest_t *test) {
    books_monthend_marked mark = world_key(october(), BOOKS_ITEM_CASH, 0, 0);
    books_monthend_closed closing = {.month_day = october(), .person = 1};
    books_monthend_reopened reopen = {.month_day = october(), .person = 1};
    books_monthend_class_set entry = {.person = 1};
    CHECK(test, monthend_bench_open());
    CHECK_EQ_U64(test, monthend_mark_check(NULL, &mark, 1), MONTHEND_UNCHECKED);
    CHECK_EQ_U64(test, monthend_mark_check(bench_months(), NULL, 1), MONTHEND_UNCHECKED);
    CHECK_EQ_U64(test, monthend_close_check(NULL, &closing, 1), MONTHEND_UNCHECKED);
    CHECK_EQ_U64(test, monthend_close_check(bench_months(), NULL, 1), MONTHEND_UNCHECKED);
    CHECK_EQ_U64(test, monthend_reopen_check(NULL, &reopen, 1), MONTHEND_UNCHECKED);
    CHECK_EQ_U64(test, monthend_reopen_check(bench_months(), NULL, 1), MONTHEND_UNCHECKED);
    CHECK_EQ_U64(test, monthend_class_check(NULL, &entry), MONTHEND_UNCHECKED);
    CHECK_EQ_U64(test, monthend_class_check(bench_months(), NULL), MONTHEND_UNCHECKED);
}

CTEST_SUITE("monthend_stored",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"mark_on_a_stored_count_past_the_limit_is_refused_full", t_mark_on_a_stored_count_past_the_limit_is_refused_full},
    {"close_and_reopen_counts_saturate_at_255", t_close_and_reopen_counts_saturate_at_255},
    {"the_rejected_count_saturates", t_the_rejected_count_saturates},
    {"stored_facts_with_extreme_fields_are_counted_not_applied",
     t_stored_facts_with_extreme_fields_are_counted_not_applied},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
    {"a_step_of_unknown_time_decides_nothing_that_needs_it", t_a_step_of_unknown_time_decides_nothing_that_needs_it},
    {"checks_refuse_missing_arguments", t_checks_refuse_missing_arguments})
