#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

enum {
    GROUP_RECORDS = 3,
    GROUP_BYTES = GROUP_RECORDS * FIXTURE_EVENT_BYTES,
    OLD_END = 64 + 2 * (72 + 40),
    SAVE_STEPS = 3 + 2,
    CUT_STEPS = 2
};

static rawfile g_file;
static fixture_visits g_visits;
static _Alignas(8) unsigned char g_torn[256];

static rawfile_rc reopen_fresh(bool read_only, rawfile_opened *opened) {
    rawfile_guard fresh = {false};
    rawfile_open_args args = fixture_args(&fresh, &g_visits);
    args.read_only = read_only;
    g_visits.count = 0;
    return rawfile_open(&g_file, &args, opened);
}

static rawfile_rc create_dying_at(uint64_t step, bool import) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    args.import = import;
    if (!fixture_start() || !fixture_fault(SIMFS_FAULT_DIE, step)) return RAWFILE_ARG;
    return rawfile_open(&g_file, &args, &opened);
}

static void t_create_die_at_each_step_leaves_no_partial_header(ctest_t *test) {
    rawfile_opened opened;
    uint64_t step;
    for (step = 1; step <= 4; step++) {
        CHECK_EQ_U64(test, create_dying_at(step, false), RAWFILE_IO);
        CHECK(test, simfs_revive(fixture_fs()));
        CHECK_EQ_U64(test, fixture_exists(fixture_name()), step == 4);
        CHECK_EQ_U64(test, reopen_fresh(false, &opened), RAWFILE_OK);
        CHECK_EQ_U64(test, opened.created, step < 4);
        CHECK_EQ_U64(test, opened.end, 64);
        CHECK_EQ_U64(test, opened.records + opened.torn_bytes, 0);
    }
}

static void t_create_converted_die_at_each_step_is_absent_or_marked(ctest_t *test) {
    rawfile_opened opened;
    uint64_t step;
    for (step = 1; step <= 4; step++) {
        CHECK_EQ_U64(test, create_dying_at(step, true), RAWFILE_IO);
        CHECK(test, simfs_revive(fixture_fs()));
        if (step < 4) {
            CHECK(test, !fixture_exists(fixture_name()));
            CHECK_EQ_U64(test, reopen_fresh(true, &opened), RAWFILE_MISSING);
            continue;
        }
        CHECK_EQ_U64(test, reopen_fresh(true, &opened), RAWFILE_OK);
        CHECK_EQ_U64(test, g_visits.count, 1);
        CHECK_EQ_U64(test, g_visits.visits[0].type, RAWFILE_IMPORT);
        CHECK_EQ_U64(test, g_visits.visits[0].offset, 64);
        CHECK_EQ_U64(test, opened.end, 128);
    }
}

static rawfile_rc commit_dying_at(uint64_t step) {
    if (!fixture_start() || !fixture_make_file(&g_file, 2, 1)) return RAWFILE_ARG;
    if (!fixture_fault(SIMFS_FAULT_DIE, step)) return RAWFILE_ARG;
    return fixture_commit(&g_file, 3, GROUP_RECORDS);
}

static void check_reopen(ctest_t *test, uint64_t torn, uint64_t records) {
    rawfile_opened opened;
    CHECK(test, g_file.guard->poisoned);
    CHECK(test, simfs_revive(fixture_fs()));
    CHECK(test, !fixture_exists(core_str_from_cstr("events.poisoned")));
    CHECK_EQ_U64(test, reopen_fresh(false, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.torn_bytes, torn);
    CHECK_EQ_U64(test, opened.records, records);
    CHECK_EQ_U64(test, g_visits.count, records);
    CHECK_EQ_U64(test, g_visits.visits[records - 1].seq, records);
    CHECK_EQ_U64(test, fixture_size(), opened.end);
}

static void t_die_at_records_append_keeps_old_groups(ctest_t *test) {
    CHECK_EQ_U64(test, commit_dying_at(1), RAWFILE_IO);
    CHECK(test, !rawfile_is_open(&g_file));
    check_reopen(test, 0, 2);
    CHECK_EQ_U64(test, fixture_size(), OLD_END);
}

static void t_die_at_records_fsync_cuts_the_group(ctest_t *test) {
    CHECK_EQ_U64(test, commit_dying_at(2), RAWFILE_IO);
    CHECK(test, simfs_revive(fixture_fs()));
    CHECK_EQ_U64(test, fixture_size(), OLD_END + GROUP_BYTES);
    check_reopen(test, GROUP_BYTES, 2);
    CHECK_EQ_U64(test, fixture_size(), OLD_END);
}

static void t_die_at_commit_append_cuts_the_group(ctest_t *test) {
    CHECK_EQ_U64(test, commit_dying_at(3), RAWFILE_IO);
    CHECK(test, simfs_revive(fixture_fs()));
    CHECK_EQ_U64(test, fixture_size(), OLD_END + GROUP_BYTES);
    check_reopen(test, GROUP_BYTES, 2);
}

static void t_die_at_commit_fsync_keeps_the_group(ctest_t *test) {
    CHECK_EQ_U64(test, commit_dying_at(4), RAWFILE_IO);
    check_reopen(test, 0, 2 + GROUP_RECORDS);
    CHECK_EQ_U64(test, fixture_size(), OLD_END + GROUP_BYTES + 40);
}

static bool make_torn_file(void) {
    if (!fixture_start() || !fixture_make_file(&g_file, 2, 1)) return false;
    if (fixture_put_events(g_torn, sizeof g_torn, 3, 2) == 0) return false;
    return fixture_append_raw(g_torn, FIXTURE_EVENT_BYTES + 20);
}

static void t_cut_die_cuts_again(ctest_t *test) {
    rawfile_opened opened;
    uint64_t step;
    for (step = 1; step <= 2; step++) {
        CHECK(test, make_torn_file());
        CHECK(test, fixture_fault(SIMFS_FAULT_DIE, SAVE_STEPS + step));
        CHECK_EQ_U64(test, reopen_fresh(false, &opened), RAWFILE_IO);
        CHECK(test, !rawfile_is_open(&g_file));
        CHECK(test, simfs_revive(fixture_fs()));
        CHECK_EQ_U64(test, fixture_size(), step == 1 ? OLD_END + FIXTURE_EVENT_BYTES + 20 : OLD_END);
        CHECK_EQ_U64(test, reopen_fresh(false, &opened), RAWFILE_OK);
        CHECK_EQ_U64(test, opened.torn_bytes, step == 1 ? FIXTURE_EVENT_BYTES + 20 : 0);
        CHECK_EQ_U64(test, opened.records, 2);
        CHECK_EQ_U64(test, g_visits.visits[1].seq, 2);
        CHECK_EQ_U64(test, fixture_size(), OLD_END);
    }
}

static void t_read_only_open_changes_nothing(ctest_t *test) {
    rawfile_opened opened;
    uint64_t steps;
    CHECK(test, make_torn_file());
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, reopen_fresh(true, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.torn_bytes, FIXTURE_EVENT_BYTES + 20);
    CHECK_EQ_U64(test, opened.end, OLD_END);
    CHECK_EQ_U64(test, opened.records, 2);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK_EQ_U64(test, fixture_size(), OLD_END + FIXTURE_EVENT_BYTES + 20);
    CHECK_EQ_U64(test, rawfile_synced_end(&g_file), OLD_END);
}

static void t_writable_open_cuts_a_torn_tail_with_one_truncate(ctest_t *test) {
    rawfile_opened opened;
    uint64_t steps;
    CHECK(test, make_torn_file());
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, reopen_fresh(false, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps + SAVE_STEPS + CUT_STEPS);
    CHECK_EQ_U64(test, opened.torn_bytes, FIXTURE_EVENT_BYTES + 20);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 3, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, reopen_fresh(false, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.records, 3);
    CHECK_EQ_U64(test, opened.torn_bytes, 0);
}

CTEST_SUITE("rawfile_crash",
            {"create_die_at_each_step_leaves_no_partial_header", t_create_die_at_each_step_leaves_no_partial_header},
            {"create_converted_die_at_each_step_is_absent_or_marked",
             t_create_converted_die_at_each_step_is_absent_or_marked},
            {"die_at_records_append_keeps_old_groups", t_die_at_records_append_keeps_old_groups},
            {"die_at_records_fsync_cuts_the_group", t_die_at_records_fsync_cuts_the_group},
            {"die_at_commit_append_cuts_the_group", t_die_at_commit_append_cuts_the_group},
            {"die_at_commit_fsync_keeps_the_group", t_die_at_commit_fsync_keeps_the_group},
            {"cut_die_cuts_again", t_cut_die_cuts_again},
            {"read_only_open_changes_nothing", t_read_only_open_changes_nothing},
            {"writable_open_cuts_a_torn_tail_with_one_truncate", t_writable_open_cuts_a_torn_tail_with_one_truncate})
