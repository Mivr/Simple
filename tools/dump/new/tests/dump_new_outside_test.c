#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "ctest/ctest.h"
#include "tools/dump/new/golden/viva_dump.h"
#include "tools/dump/new/tests/dumpkit.h"

enum {
    LINE_BYTES = 256,
    OUTSIDE_SELECTORS = 23,
    OUTSIDE_STARTING_EMPTY = 20,
    OUTSIDE_DERIVED = 1,
    OUTSIDE_WAITING = 2,
    FIXTURE_NIGHTS = 3,
    RAISED_CAP_NIGHTS = 64,
    SUBJECT_HEX = 32
};

typedef struct outside_tally {
    size_t outside;
    size_t by_class[DUMP_NEW_NOT_COMPARED_YET + 1];
} outside_tally;

static char expected[LINE_BYTES];

static bool derived_has(const char *line) {
    for (size_t index = 0; index < dumpkit_derived_count(); index++) {
        if (strcmp(dumpkit_derived_line(index), line) == 0) return true;
    }
    return false;
}

static bool dumped_viva(uint32_t nights) {
    dump_new_report report;
    return dumpkit_prepare_viva(nights) && dumpkit_dump_new(&report) == DUMP_NEW_OK;
}

static bool raised_for(const char *record) {
    const char *subject = strstr(record, " subject=04000000");
    if (strncmp(record, "notify.record ", 14) != 0 || strstr(record, " kind=3329 ") == NULL || subject == NULL) return false;
    snprintf(expected, sizeof expected, "viva_sync.raised kind=3329 subject=%.*s", SUBJECT_HEX, subject + 9);
    return true;
}

static size_t raised_of_old_records(const unsigned char *golden, size_t length, size_t *records) {
    size_t found = 0;
    for (size_t index = 0; index < dumpkit_golden_count(golden, length); index++) {
        if (!raised_for(dumpkit_golden_line(golden, length, index))) continue;
        (*records)++;
        if (derived_has(expected)) found++;
    }
    return found;
}

static void t_old_and_new_dumps_equal_for_viva_raises(ctest_t *test) {
    size_t difference;
    CHECK(test, dumped_viva(FIXTURE_NIGHTS));
    difference = dumpkit_first_difference(golden_viva_dump, golden_viva_dump_len);
    if (difference != dumpkit_no_difference()) {
        CHECK_EQ_STR(test, dumpkit_new_line(difference), dumpkit_golden_line(golden_viva_dump, golden_viva_dump_len, difference));
    }
    CHECK_EQ_U64(test, dumpkit_new_count(), dumpkit_golden_count(golden_viva_dump, golden_viva_dump_len));
    CHECK_EQ_U64(test, dumpkit_initial_equal_count(), dumpkit_initial_count());
}

static void t_viva_syncs_raised_set_is_derived_and_equals_notify_raised(ctest_t *test) {
    size_t records = 0;
    CHECK(test, dumped_viva(FIXTURE_NIGHTS));
    CHECK_EQ_U64(test, raised_of_old_records(golden_viva_dump, golden_viva_dump_len, &records), 3);
    CHECK_EQ_U64(test, records, 3);
    CHECK_EQ_U64(test, dumpkit_count_prefix("viva_sync.raised "), 3);
    CHECK(test, derived_has("viva_sync.raised kind=3329 subject=04000000315100000000000000000000"));
    CHECK(test, derived_has("viva_sync.counts raised=3 pending=0 ignored=1 rest_initial=1"));
}

static size_t raised_of_new_records(size_t *records) {
    size_t found = 0;
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        if (!raised_for(dumpkit_new_line(index))) continue;
        (*records)++;
        if (derived_has(expected)) found++;
    }
    return found;
}

static void t_sixty_four_failing_nights_are_all_raised(ctest_t *test) {
    size_t records = 0;
    CHECK(test, dumped_viva(RAISED_CAP_NIGHTS));
    CHECK_EQ_U64(test, raised_of_new_records(&records), 64);
    CHECK_EQ_U64(test, records, 64);
    CHECK(test, derived_has("viva_sync.counts raised=64 pending=0 ignored=1 rest_initial=1"));
}

static bool count_outside(void *context, const dump_new_selector *selector) {
    outside_tally *found = context;
    const dump_new_row *row = dump_new_row_of(selector->declared->name);
    if (selector->system != CLUB_OUTSIDE || row == NULL) return true;
    found->outside++;
    found->by_class[row->kind]++;
    return true;
}

static void t_every_outside_selector_is_classified(ctest_t *test) {
    outside_tally found;
    memset(&found, 0, sizeof found);
    CHECK(test, dumped_viva(FIXTURE_NIGHTS));
    CHECK(test, dump_new_walk(dumpkit_replay(), &club_application, count_outside, &found));
    CHECK_EQ_U64(test, found.outside, OUTSIDE_SELECTORS);
    CHECK_EQ_U64(test, found.by_class[DUMP_NEW_STARTING_EMPTY], OUTSIDE_STARTING_EMPTY);
    CHECK_EQ_U64(test, found.by_class[DUMP_NEW_DERIVED], OUTSIDE_DERIVED);
    CHECK_EQ_U64(test, found.by_class[DUMP_NEW_NOT_COMPARED_YET], OUTSIDE_WAITING);
    CHECK(test, dump_new_row_of("viva.sync")->kind == DUMP_NEW_DERIVED);
    CHECK(test, dump_new_row_of("outside.status")->kind == DUMP_NEW_STARTING_EMPTY);
}

static void check_outside_initial(ctest_t *test) {
    dump_new_report report;
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_outside_initial_count(), OUTSIDE_STARTING_EMPTY);
    CHECK_EQ_U64(test, dumpkit_outside_initial_equal_count(), OUTSIDE_STARTING_EMPTY);
}

static void t_other_outside_selectors_are_initial_after_a_conversion(ctest_t *test) {
    CHECK(test, dumpkit_prepare_viva(FIXTURE_NIGHTS));
    check_outside_initial(test);
    CHECK(test, dumpkit_prepare_money());
    check_outside_initial(test);
    CHECK(test, dumpkit_prepare_rich());
    check_outside_initial(test);
    CHECK(test, dumpkit_prepare_venue());
    check_outside_initial(test);
}

CTEST_SUITE("dump_new_outside", {"old_and_new_dumps_equal_for_viva_raises", t_old_and_new_dumps_equal_for_viva_raises},
            {"viva_syncs_raised_set_is_derived_and_equals_notify_raised",
             t_viva_syncs_raised_set_is_derived_and_equals_notify_raised},
            {"sixty_four_failing_nights_are_all_raised", t_sixty_four_failing_nights_are_all_raised},
            {"every_outside_selector_is_classified", t_every_outside_selector_is_classified},
            {"other_outside_selectors_are_initial_after_a_conversion",
             t_other_outside_selectors_are_initial_after_a_conversion})
