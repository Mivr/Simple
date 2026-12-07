#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

enum { SUBJECTS = MONTHEND_ACCOUNT_SUBJECT_MAX + 1 };

static const char k_reason[] = "Checked against the paper copy";

static monthend_months filled;

static int32_t first_month(void) {
    return world_month("2000-01");
}

static bool close_months(uint32_t count) {
    int32_t month = first_month();
    for (uint32_t closed = 0; closed < count; closed++) {
        if (!world_close_month(month)) return false;
        month = eutime_month_next(month);
    }
    return true;
}

static world_mark numbered_waiver(uint32_t number) {
    int32_t month = first_month();
    for (uint32_t step = 0; step < number / SUBJECTS; step++) month = eutime_month_next(month);
    return world_waiver(month, BOOKS_ITEM_STATEMENTS, (uint8_t)(number % SUBJECTS), k_reason);
}

static void build_marks(void) {
    memset(&filled, 0, sizeof filled);
    for (uint32_t number = 0; number < MONTHEND_MARKS_CAP; number++) {
        world_mark mark = numbered_waiver(number);
        monthend_mark_row *row = &filled.marks[number];
        row->month_day = mark.request.month_day;
        row->item = mark.request.item;
        row->action = mark.request.action;
        row->subject = mark.request.subject;
        row->person = WORLD_PERSON;
        row->decided_utc = mark.seconds;
        memcpy(row->note, mark.request.note, sizeof row->note);
    }
    filled.n_marks = MONTHEND_MARKS_CAP;
}

static bool fill_marks(void) {
    build_marks();
    return monthend_bench_preset(&filled);
}

static bool fill_classes(void) {
    memset(&filled, 0, sizeof filled);
    for (uint32_t seed = 0; seed < MONTHEND_CLASSES_CAP; seed++) {
        world_eik_of(seed, filled.classes[seed].eik);
        filled.classes[seed].supplier_class = BOOKS_CLASS_STOCK;
        filled.classes[seed].person = WORLD_PERSON;
    }
    filled.n_classes = MONTHEND_CLASSES_CAP;
    return monthend_bench_preset(&filled);
}

static void t_the_241st_month_is_full_but_a_held_month_still_closes(ctest_t *test) {
    int32_t month = first_month();
    world_reopen reopen = world_reopening(month, "Recount");
    world_close next = world_closing(world_month("2020-01"));
    CHECK(test, monthend_bench_open());
    CHECK(test, close_months(MONTHEND_MONTHS_CAP));
    CHECK_EQ_U64(test, bench_months()->n_months, MONTHEND_MONTHS_CAP);
    CHECK_EQ_U64(test, world_close_outcome(&next), BOOKS_MONTHEND_REJECT_FULL);
    CHECK(test, !monthend_month_closed(bench_months(), world_month("2020-01")));
    CHECK_EQ_U64(test, world_reopen_outcome(&reopen), BENCH_ACCEPTED);
    CHECK(test, world_close_month(month));
    CHECK_EQ_U64(test, monthend_month_of(bench_months(), month)->closes, 2);
    CHECK(test, monthend_month_closed(bench_months(), world_month("2019-12")));
}

static void t_the_2049th_mark_is_full_but_held_marks_still_change(ctest_t *test) {
    world_mark extra = numbered_waiver(MONTHEND_MARKS_CAP);
    world_mark held = numbered_waiver(7);
    world_mark withdraw = held;
    CHECK(test, monthend_bench_open());
    CHECK(test, fill_marks());
    CHECK_EQ_U64(test, world_mark_outcome(&extra), BOOKS_MONTHEND_REJECT_FULL);
    world_set_note(&held, "Another reason");
    CHECK_EQ_U64(test, world_mark_outcome(&held), BENCH_ACCEPTED);
    withdraw.request.action = BOOKS_MARK_WITHDRAW;
    world_set_note(&withdraw, NULL);
    CHECK_EQ_U64(test, world_mark_outcome(&withdraw), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, world_mark_outcome(&extra), BOOKS_MONTHEND_REJECT_FULL);
    CHECK_EQ_U64(test, world_mark_outcome(&held), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_months()->n_marks, MONTHEND_MARKS_CAP);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 2);
}

static void t_the_513th_class_is_full_but_held_classes_still_change(ctest_t *test) {
    world_class extra = world_class_of("", BOOKS_CLASS_RENT);
    world_class held = world_class_of("", BOOKS_CLASS_OTHER);
    CHECK(test, monthend_bench_open());
    CHECK(test, fill_classes());
    world_eik_of(MONTHEND_CLASSES_CAP, extra.request.eik);
    extra.request.eik_len = 9;
    world_eik_of(100, held.request.eik);
    held.request.eik_len = 9;
    CHECK_EQ_U64(test, world_class_outcome(&extra), BOOKS_MONTHEND_REJECT_FULL);
    CHECK_EQ_U64(test, world_class_outcome(&held), BENCH_ACCEPTED);
    held.request.supplier_class = BOOKS_CLASS_NONE;
    CHECK_EQ_U64(test, world_class_outcome(&held), BENCH_ACCEPTED);
    extra.request.supplier_class = BOOKS_CLASS_NONE;
    CHECK_EQ_U64(test, world_class_outcome(&extra), BENCH_NOTHING);
    CHECK_EQ_U64(test, bench_months()->n_classes, MONTHEND_CLASSES_CAP);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 1);
}

static void t_marks_through_the_handler_equal_the_filled_rows(ctest_t *test) {
    CHECK(test, monthend_bench_open());
    for (uint32_t number = 0; number < 64u; number++) {
        world_mark mark = numbered_waiver(number);
        CHECK_EQ_U64(test, world_mark_outcome(&mark), BENCH_ACCEPTED);
    }
    build_marks();
    CHECK_EQ_U64(test, bench_months()->n_marks, 64);
    CHECK_EQ_MEM(test, bench_months()->marks, 64 * sizeof filled.marks[0], filled.marks, 64 * sizeof filled.marks[0]);
}

CTEST_SUITE("monthend_capacity",
    {"the_241st_month_is_full_but_a_held_month_still_closes",
     t_the_241st_month_is_full_but_a_held_month_still_closes},
    {"the_2049th_mark_is_full_but_held_marks_still_change", t_the_2049th_mark_is_full_but_held_marks_still_change},
    {"the_513th_class_is_full_but_held_classes_still_change",
     t_the_513th_class_is_full_but_held_classes_still_change},
    {"marks_through_the_handler_equal_the_filled_rows", t_marks_through_the_handler_equal_the_filled_rows})
