#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

enum {
    FIRST_RECORDS = 2,
    SECOND_RECORDS = 3,
    SECOND_BYTES = SECOND_RECORDS * FIXTURE_EVENT_BYTES,
    FIRST_END = 64 + FIRST_RECORDS * FIXTURE_EVENT_BYTES + 40,
    RECORDS_APPEND = 3,
    COMMIT_APPEND = 4
};

static rawfile g_file;
static fixture_visits g_visits;
static tear_state g_tear;

static rawfile_rc commit_torn(uint32_t arm_before, uint64_t torn) {
    static rawfile_guard guard;
    simfs_fault_t tear = {SIMFS_FAULT_TORN_APPEND, torn};
    simfs_fault_t die = {SIMFS_FAULT_DIE, 2};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    guard.poisoned = false;
    if (!fixture_start()) return RAWFILE_ARG;
    args.files = tear_port(&g_tear, arm_before, tear, die);
    if (rawfile_open(&g_file, &args, &opened) != RAWFILE_OK) return RAWFILE_ARG;
    if (fixture_commit(&g_file, 1, FIRST_RECORDS) != RAWFILE_OK) return RAWFILE_ARG;
    return fixture_commit(&g_file, 1 + FIRST_RECORDS, SECOND_RECORDS);
}

static bool reopen_cuts(uint64_t torn) {
    rawfile_guard fresh = {false};
    rawfile_opened opened;
    if (!simfs_revive(fixture_fs())) return false;
    if (fixture_size() != FIRST_END + torn) return false;
    if (fixture_open(&g_file, &fresh, &g_visits, &opened) != RAWFILE_OK) return false;
    if (opened.torn_bytes != torn || opened.records != FIRST_RECORDS || opened.groups != 1) return false;
    if (g_visits.count != FIRST_RECORDS || g_visits.visits[FIRST_RECORDS - 1].seq != FIRST_RECORDS) return false;
    return fixture_size() == FIRST_END && rawfile_synced_end(&g_file) == FIRST_END;
}

static void t_torn_records_at_every_byte_are_cut(ctest_t *test) {
    uint32_t torn;
    uint32_t cut_right = 0;
    for (torn = 0; torn <= SECOND_BYTES; torn++) {
        CHECK_EQ_U64(test, commit_torn(RECORDS_APPEND, torn), RAWFILE_IO);
        if (reopen_cuts(torn)) cut_right++;
    }
    CHECK_EQ_U64(test, cut_right, SECOND_BYTES + 1);
    CHECK_EQ_U64(test, g_tear.appends, RECORDS_APPEND);
}

static void t_torn_commit_at_every_byte_is_cut(ctest_t *test) {
    uint32_t torn;
    uint32_t cut_right = 0;
    for (torn = 0; torn < RAWFILE_COMMIT_BYTES; torn++) {
        CHECK_EQ_U64(test, commit_torn(COMMIT_APPEND, torn), RAWFILE_IO);
        if (reopen_cuts(SECOND_BYTES + torn)) cut_right++;
    }
    CHECK_EQ_U64(test, cut_right, RAWFILE_COMMIT_BYTES);
    CHECK_EQ_U64(test, g_tear.appends, COMMIT_APPEND);
}

static void t_tear_port_arms_nothing_before_the_chosen_append(ctest_t *test) {
    rawfile_opened opened;
    rawfile_guard fresh = {false};
    CHECK_EQ_U64(test, commit_torn(COMMIT_APPEND + 1, 0), RAWFILE_OK);
    CHECK_EQ_U64(test, g_tear.appends, COMMIT_APPEND);
    CHECK_EQ_U64(test, fixture_open(&g_file, &fresh, &g_visits, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.records, FIRST_RECORDS + SECOND_RECORDS);
}

CTEST_SUITE("rawfile_tear",
            {"torn_records_at_every_byte_are_cut", t_torn_records_at_every_byte_are_cut},
            {"torn_commit_at_every_byte_is_cut", t_torn_commit_at_every_byte_is_cut},
            {"tear_port_arms_nothing_before_the_chosen_append", t_tear_port_arms_nothing_before_the_chosen_append})
