#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthend/tests/mefx.h"

static monthend_slice_t g_slice;
static ev_t g_out[MEFX_FACTS_CAP];

static uint8_t fresh(monthend_class_t entry) {
    memset(&g_slice, 0, sizeof g_slice);
    return mefx_class_outcome(&g_slice, &entry);
}

static uint8_t again(monthend_class_t entry) {
    return mefx_class_outcome(&g_slice, &entry);
}

static bool eik_at(uint32_t position, const char *expected) {
    monthend_class_t key = mefx_class(expected, MONTHEND_CLASS_NONE);
    return memcmp(g_slice.classes[position].eik, key.eik, sizeof key.eik) == 0;
}

static uint8_t class_of(const char *eik) {
    return monthend_class(&g_slice, core_str_from_cstr(eik));
}

static void t_a_class_is_set_by_eik_and_read_back(ctest_t *test) {
    monthend_class_t entry = mefx_class(mefx_eik_short, MONTHEND_CLASS_SECURITY);
    monthend_class_t set;
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, mefx_emitted(mefx_run(&g_slice, MONTHEND_PUT_CLASS, &entry, sizeof entry, g_out), g_out,
                             MONTHEND_CLASS_SET));
    CHECK(test, ev_get(&g_out[0], &monthend_types[7], &set, sizeof set));
    CHECK_EQ_MEM(test, &set, sizeof set, &entry, sizeof entry);
    CHECK_EQ_U64(test, class_of(mefx_eik_short), MONTHEND_CLASS_SECURITY);
    CHECK_EQ_U64(test, class_of(mefx_eik_long), MONTHEND_CLASS_NONE);
    CHECK_EQ_U64(test, class_of(mefx_eik_other), MONTHEND_CLASS_NONE);
    CHECK_EQ_U64(test, g_slice.n_classes, 1);
    CHECK_EQ_U64(test, g_slice.classes[0].person, MEFX_PERSON);
}

static void t_the_same_class_gives_nothing_and_another_replaces_it(ctest_t *test) {
    monthend_class_t entry = mefx_class(mefx_eik_long, MONTHEND_CLASS_RENT);
    CHECK_EQ_U64(test, fresh(entry), MEFX_ACCEPTED);
    entry.person = MEFX_OTHER_PERSON;
    CHECK_EQ_U64(test, again(entry), MEFX_NOTHING);
    entry.class = MONTHEND_CLASS_UTILITIES;
    CHECK_EQ_U64(test, again(entry), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, class_of(mefx_eik_long), MONTHEND_CLASS_UTILITIES);
    CHECK_EQ_U64(test, g_slice.classes[0].person, MEFX_OTHER_PERSON);
    CHECK_EQ_U64(test, g_slice.n_classes, 1);
}

static void t_class_zero_removes_and_the_row_is_kept(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(mefx_class(mefx_eik_short, MONTHEND_CLASS_NONE)), MEFX_NOTHING);
    CHECK_EQ_U64(test, g_slice.n_classes, 0);
    CHECK_EQ_U64(test, again(mefx_class(mefx_eik_short, MONTHEND_CLASS_FEES)), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again(mefx_class(mefx_eik_short, MONTHEND_CLASS_NONE)), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, class_of(mefx_eik_short), MONTHEND_CLASS_NONE);
    CHECK_EQ_U64(test, g_slice.n_classes, 1);
    CHECK_EQ_U64(test, g_slice.classes[0].class, MONTHEND_CLASS_NONE);
    CHECK_EQ_U64(test, again(mefx_class(mefx_eik_short, MONTHEND_CLASS_NONE)), MEFX_NOTHING);
    CHECK_EQ_U64(test, again(mefx_class(mefx_eik_short, MONTHEND_CLASS_OTHER)), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, g_slice.n_classes, 1);
}

static void t_classes_stay_in_ascending_eik_order(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(mefx_class(mefx_eik_short, MONTHEND_CLASS_STOCK)), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again(mefx_class(mefx_eik_other, MONTHEND_CLASS_MARKETING)), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again(mefx_class(mefx_eik_long, MONTHEND_CLASS_EQUIPMENT)), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, g_slice.n_classes, 3);
    CHECK(test, eik_at(0, mefx_eik_other));
    CHECK(test, eik_at(1, mefx_eik_short));
    CHECK(test, eik_at(2, mefx_eik_long));
    CHECK_EQ_U64(test, class_of(mefx_eik_short), MONTHEND_CLASS_STOCK);
    CHECK_EQ_U64(test, class_of(mefx_eik_long), MONTHEND_CLASS_EQUIPMENT);
    CHECK_EQ_U64(test, class_of(mefx_eik_other), MONTHEND_CLASS_MARKETING);
}

static void t_a_bad_eik_class_person_or_reserved_is_a_bad_field(ctest_t *test) {
    monthend_class_t entry = mefx_class(mefx_eik_short, MONTHEND_CLASS_STOCK);
    CHECK_EQ_U64(test, fresh(mefx_class("301122331", MONTHEND_CLASS_STOCK)), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(mefx_class("3011223300048", MONTHEND_CLASS_STOCK)), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(mefx_class("3011223300", MONTHEND_CLASS_STOCK)), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(mefx_class("30112233", MONTHEND_CLASS_STOCK)), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(mefx_class("", MONTHEND_CLASS_STOCK)), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(mefx_class(mefx_eik_short, MONTHEND_CLASSES + 1)), MONTHEND_REJECT_BAD_FIELD);
    entry.eik[11] = '7';
    CHECK_EQ_U64(test, fresh(entry), MONTHEND_REJECT_BAD_FIELD);
    entry = mefx_class(mefx_eik_short, MONTHEND_CLASS_STOCK);
    entry.person = 0;
    CHECK_EQ_U64(test, fresh(entry), MONTHEND_REJECT_BAD_FIELD);
    entry = mefx_class(mefx_eik_short, MONTHEND_CLASS_STOCK);
    entry.reserved = 1;
    CHECK_EQ_U64(test, fresh(entry), MONTHEND_REJECT_BAD_FIELD);
    entry = mefx_class(mefx_eik_short, MONTHEND_CLASS_STOCK);
    entry.reserved2 = 1;
    CHECK_EQ_U64(test, fresh(entry), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, g_slice.n_rejected, 1);
    CHECK_EQ_U64(test, g_slice.n_classes, 0);
}

static void t_the_class_selector_reads_only_whole_eiks(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(mefx_class(mefx_eik_long, MONTHEND_CLASS_SERVICES)), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, class_of("301122330004"), MONTHEND_CLASS_NONE);
    CHECK_EQ_U64(test, class_of("30112233000490"), MONTHEND_CLASS_NONE);
    CHECK_EQ_U64(test, class_of(""), MONTHEND_CLASS_NONE);
    CHECK_EQ_U64(test, monthend_class(NULL, core_str_from_cstr(mefx_eik_long)), MONTHEND_CLASS_NONE);
}

CTEST_SUITE("monthend_class",
    {"a_class_is_set_by_eik_and_read_back", t_a_class_is_set_by_eik_and_read_back},
    {"the_same_class_gives_nothing_and_another_replaces_it", t_the_same_class_gives_nothing_and_another_replaces_it},
    {"class_zero_removes_and_the_row_is_kept", t_class_zero_removes_and_the_row_is_kept},
    {"classes_stay_in_ascending_eik_order", t_classes_stay_in_ascending_eik_order},
    {"a_bad_eik_class_person_or_reserved_is_a_bad_field", t_a_bad_eik_class_person_or_reserved_is_a_bad_field},
    {"the_class_selector_reads_only_whole_eiks", t_the_class_selector_reads_only_whole_eiks})
