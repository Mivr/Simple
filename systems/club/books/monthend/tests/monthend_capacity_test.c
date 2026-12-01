#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthend/tests/mefx.h"

enum { SUBJECTS = MONTHEND_ACCOUNT_SUBJECT_MAX + 1 };

static monthend_slice_t g_slice;

static const char k_reason[] = "Checked against the paper copy";

static int32_t first_month(void) {
    return mefx_month("2000-01");
}

static bool close_months(uint32_t count) {
    int32_t month = first_month();
    uint32_t closed;
    for (closed = 0; closed < count; closed++) {
        if (!mefx_close_month(&g_slice, month)) return false;
        month = eutime_month_next(month);
    }
    return true;
}

static monthend_mark_t numbered_waiver(uint32_t number) {
    int32_t month = first_month();
    uint32_t step;
    for (step = 0; step < number / SUBJECTS; step++) month = eutime_month_next(month);
    return mefx_waiver(month, MONTHEND_ITEM_STATEMENTS, (uint8_t)(number % SUBJECTS), 0, k_reason);
}

static bool fill_marks(void) {
    uint32_t number;
    for (number = 0; number < MONTHEND_MARKS_CAP; number++) {
        monthend_mark_t mark = numbered_waiver(number);
        if (mefx_mark_outcome(&g_slice, &mark) != MEFX_ACCEPTED) return false;
    }
    return g_slice.n_marks == MONTHEND_MARKS_CAP;
}

static bool fill_classes(void) {
    uint32_t seed;
    for (seed = 0; seed < MONTHEND_CLASSES_CAP; seed++) {
        monthend_class_t entry = mefx_class("", MONTHEND_CLASS_STOCK);
        mefx_eik_of(seed, entry.eik);
        if (mefx_class_outcome(&g_slice, &entry) != MEFX_ACCEPTED) return false;
    }
    return g_slice.n_classes == MONTHEND_CLASSES_CAP;
}

static void t_the_241st_month_is_full_but_a_held_month_still_closes(ctest_t *test) {
    int32_t month = first_month();
    monthend_reopen_t reopen = mefx_reopen(month, "Recount");
    monthend_close_t next;
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, close_months(MONTHEND_MONTHS_CAP));
    CHECK_EQ_U64(test, g_slice.n_months, MONTHEND_MONTHS_CAP);
    next = mefx_close(mefx_month("2020-01"));
    CHECK_EQ_U64(test, mefx_close_outcome(&g_slice, &next), MONTHEND_REJECT_FULL);
    CHECK(test, !monthend_month_closed(&g_slice, mefx_month("2020-01")));
    CHECK_EQ_U64(test, mefx_reopen_outcome(&g_slice, &reopen), MEFX_ACCEPTED);
    CHECK(test, mefx_close_month(&g_slice, month));
    CHECK_EQ_U64(test, monthend_month(&g_slice, month)->closes, 2);
    CHECK(test, monthend_month_closed(&g_slice, mefx_month("2019-12")));
}

static void t_the_2049th_mark_is_full_but_held_marks_still_change(ctest_t *test) {
    monthend_mark_t extra = numbered_waiver(MONTHEND_MARKS_CAP);
    monthend_mark_t held = numbered_waiver(7);
    monthend_mark_t withdraw = held;
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, fill_marks());
    CHECK_EQ_U64(test, mefx_mark_outcome(&g_slice, &extra), MONTHEND_REJECT_FULL);
    memset(held.note, 0, sizeof held.note);
    memcpy(held.note, "Another reason", strlen("Another reason"));
    CHECK_EQ_U64(test, mefx_mark_outcome(&g_slice, &held), MEFX_ACCEPTED);
    withdraw.action = MONTHEND_WITHDRAW;
    memset(withdraw.note, 0, sizeof withdraw.note);
    CHECK_EQ_U64(test, mefx_mark_outcome(&g_slice, &withdraw), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, mefx_mark_outcome(&g_slice, &extra), MONTHEND_REJECT_FULL);
    CHECK_EQ_U64(test, mefx_mark_outcome(&g_slice, &held), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, g_slice.n_marks, MONTHEND_MARKS_CAP);
    CHECK_EQ_U64(test, g_slice.n_rejected, 2);
}

static void t_the_513th_class_is_full_but_held_classes_still_change(ctest_t *test) {
    monthend_class_t extra = mefx_class("", MONTHEND_CLASS_RENT);
    monthend_class_t held = mefx_class("", MONTHEND_CLASS_OTHER);
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, fill_classes());
    mefx_eik_of(MONTHEND_CLASSES_CAP, extra.eik);
    mefx_eik_of(100, held.eik);
    CHECK_EQ_U64(test, mefx_class_outcome(&g_slice, &extra), MONTHEND_REJECT_FULL);
    CHECK_EQ_U64(test, mefx_class_outcome(&g_slice, &held), MEFX_ACCEPTED);
    held.class = MONTHEND_CLASS_NONE;
    CHECK_EQ_U64(test, mefx_class_outcome(&g_slice, &held), MEFX_ACCEPTED);
    extra.class = MONTHEND_CLASS_NONE;
    CHECK_EQ_U64(test, mefx_class_outcome(&g_slice, &extra), MEFX_NOTHING);
    CHECK_EQ_U64(test, g_slice.n_classes, MONTHEND_CLASSES_CAP);
    CHECK_EQ_U64(test, g_slice.n_rejected, 1);
}

CTEST_SUITE("monthend_capacity",
    {"the_241st_month_is_full_but_a_held_month_still_closes",
     t_the_241st_month_is_full_but_a_held_month_still_closes},
    {"the_2049th_mark_is_full_but_held_marks_still_change", t_the_2049th_mark_is_full_but_held_marks_still_change},
    {"the_513th_class_is_full_but_held_classes_still_change",
     t_the_513th_class_is_full_but_held_classes_still_change})
