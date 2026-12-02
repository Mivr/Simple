#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

enum { TORN = 50 };

static rawfile g_file;
static fixture_visits g_visits;

static core_str_t mark_name(void) {
    return core_str_from_cstr("events.poisoned");
}

static rawfile_rc open_as(rawfile_guard *guard, bool read_only, rawfile_opened *opened) {
    rawfile_open_args args = fixture_args(guard, &g_visits);
    args.read_only = read_only;
    g_visits.count = 0;
    return rawfile_open(&g_file, &args, opened);
}

static bool mark_reads(const char *want) {
    ports_kfs_t port = fixture_port();
    char text[32];
    size_t size = 0;
    if (port.ops->read_all(port.ctx, mark_name(), text, sizeof text, &size) != PORTS_KFS_OK) return false;
    return size == strlen(want) && memcmp(text, want, size) == 0;
}

static void check_failure_left_no_trace(ctest_t *test, rawfile_rc result, rawfile_rc want, uint64_t synced) {
    rawfile_guard fresh = {false};
    rawfile_opened opened;
    CHECK_EQ_U64(test, result, want);
    CHECK(test, !rawfile_is_open(&g_file));
    CHECK(test, !g_file.guard->poisoned);
    CHECK(test, !fixture_exists(mark_name()));
    CHECK_EQ_U64(test, fixture_size(), synced);
    CHECK_EQ_U64(test, open_as(g_file.guard, false, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.records, 2);
    CHECK_EQ_U64(test, opened.torn_bytes, 0);
    CHECK_EQ_U64(test, open_as(&fresh, false, &opened), RAWFILE_OK);
}

static uint64_t start_two_groups(void) {
    if (!fixture_start() || !fixture_make_file(&g_file, 2, 1)) return 0;
    return rawfile_synced_end(&g_file);
}

static void t_records_fsync_failure_truncates_and_closes(ctest_t *test) {
    uint64_t synced = start_two_groups();
    CHECK(test, fixture_fault(SIMFS_FAULT_FSYNC_IO, 1));
    check_failure_left_no_trace(test, fixture_commit(&g_file, 3, 3), RAWFILE_IO, synced);
}

static void t_commit_fsync_failure_truncates_and_closes(ctest_t *test) {
    uint64_t synced = start_two_groups();
    CHECK(test, fixture_fault(SIMFS_FAULT_FSYNC_IO, 2));
    check_failure_left_no_trace(test, fixture_commit(&g_file, 3, 3), RAWFILE_IO, synced);
}

static void t_crash_reported_then_truncated_keeps_synced_end(ctest_t *test) {
    uint64_t synced = start_two_groups();
    CHECK(test, fixture_fault(SIMFS_FAULT_CRASH, 3));
    check_failure_left_no_trace(test, fixture_commit(&g_file, 3, 3), RAWFILE_IO, synced);
}

static void t_no_space_closes_file(ctest_t *test) {
    uint64_t synced = start_two_groups();
    CHECK(test, fixture_fault(SIMFS_FAULT_NO_SPACE, synced));
    check_failure_left_no_trace(test, fixture_commit(&g_file, 3, 3), RAWFILE_NO_SPACE, synced);
}

static void t_no_space_for_the_commit_record_closes_file(ctest_t *test) {
    uint64_t synced = start_two_groups();
    CHECK(test, fixture_fault(SIMFS_FAULT_NO_SPACE, synced + 3 * FIXTURE_EVENT_BYTES));
    check_failure_left_no_trace(test, fixture_commit(&g_file, 3, 3), RAWFILE_NO_SPACE, synced);
}

static void check_poisoned_opens(ctest_t *test, rawfile_guard *poisoned, uint64_t synced) {
    rawfile_guard fresh = {false};
    rawfile_opened opened;
    uint64_t steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, open_as(poisoned, false, &opened), RAWFILE_POISONED);
    CHECK_EQ_U64(test, open_as(poisoned, true, &opened), RAWFILE_POISONED);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK_EQ_U64(test, open_as(&fresh, false, &opened), RAWFILE_POISONED);
    CHECK_EQ_U64(test, fixture_size(), synced + TORN);
    CHECK_EQ_U64(test, open_as(&fresh, true, &opened), RAWFILE_OK);
    CHECK(test, opened.poisoned);
    CHECK_EQ_U64(test, opened.records, 2);
    CHECK_EQ_U64(test, opened.torn_bytes, TORN);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
}

static void t_failed_truncate_poisons_guard_and_disk(ctest_t *test) {
    rawfile_guard fresh = {false};
    rawfile_opened opened;
    uint64_t synced = start_two_groups();
    rawfile_guard *guard = g_file.guard;
    CHECK(test, fixture_fault(SIMFS_FAULT_TORN_APPEND, TORN));
    CHECK(test, fixture_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_U64(test, fixture_commit(&g_file, 3, 3), RAWFILE_IO);
    CHECK(test, !rawfile_is_open(&g_file));
    CHECK(test, guard->poisoned);
    CHECK(test, mark_reads("288\n"));
    CHECK_EQ_U64(test, synced, 288);
    check_poisoned_opens(test, guard, synced);
    CHECK_EQ_U64(test, rawfile_unpoison(fixture_port(), fixture_name()), RAWFILE_OK);
    CHECK(test, !fixture_exists(mark_name()));
    CHECK_EQ_U64(test, open_as(guard, false, &opened), RAWFILE_POISONED);
    CHECK_EQ_U64(test, open_as(&fresh, false, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.torn_bytes, TORN);
    CHECK_EQ_U64(test, fixture_size(), synced);
}

static bool make_mark(void) {
    ports_kfs_t port = fixture_port();
    return port.ops->replace(port.ctx, mark_name(), "7\n", 2, 0600) == PORTS_KFS_OK;
}

static void t_writable_open_of_a_marked_file_is_poisoned(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    CHECK(test, fixture_start());
    CHECK(test, make_mark());
    CHECK_EQ_U64(test, open_as(&guard, false, &opened), RAWFILE_POISONED);
    CHECK(test, !fixture_exists(fixture_name()));
    CHECK(test, !guard.poisoned);
    CHECK(test, !rawfile_is_open(&g_file));
}

static void t_read_only_open_of_a_marked_file_reports_poisoned(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    CHECK(test, start_two_groups() > 0);
    CHECK(test, make_mark());
    CHECK_EQ_U64(test, open_as(&guard, true, &opened), RAWFILE_OK);
    CHECK(test, opened.poisoned);
    CHECK_EQ_U64(test, opened.records, 2);
    CHECK(test, rawfile_is_open(&g_file));
    CHECK_EQ_U64(test, fixture_commit(&g_file, 3, 1), RAWFILE_CLOSED);
    CHECK(test, rawfile_unpoison(fixture_port(), fixture_name()) == RAWFILE_OK);
    CHECK_EQ_U64(test, open_as(&guard, true, &opened), RAWFILE_OK);
    CHECK(test, !opened.poisoned);
}

static void t_unpoison_without_a_mark_is_ok(ctest_t *test) {
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, rawfile_unpoison(fixture_port(), fixture_name()), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
}

static void t_unpoison_refuses_bad_arguments(ctest_t *test) {
    ports_kfs_t none = {NULL, NULL};
    char name[56];
    core_str_t long_name = {name, sizeof name};
    memset(name, 'n', sizeof name);
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, rawfile_unpoison(none, fixture_name()), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_unpoison(fixture_port(), long_name), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_unpoison(fixture_port(), core_str_from_cstr("")), RAWFILE_ARG);
}

static void t_unpoison_reports_a_failed_remove_as_io(ctest_t *test) {
    CHECK(test, fixture_start());
    CHECK(test, make_mark());
    CHECK(test, fixture_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_U64(test, rawfile_unpoison(fixture_port(), fixture_name()), RAWFILE_IO);
    CHECK(test, fixture_exists(mark_name()));
}

static void t_unpoison_does_not_reset_a_guard(ctest_t *test) {
    rawfile_guard guard = {true};
    rawfile_opened opened;
    CHECK(test, fixture_start());
    CHECK(test, make_mark());
    CHECK_EQ_U64(test, rawfile_unpoison(fixture_port(), fixture_name()), RAWFILE_OK);
    CHECK(test, guard.poisoned);
    CHECK_EQ_U64(test, open_as(&guard, false, &opened), RAWFILE_POISONED);
}

CTEST_SUITE("rawfile_fault",
            {"records_fsync_failure_truncates_and_closes", t_records_fsync_failure_truncates_and_closes},
            {"commit_fsync_failure_truncates_and_closes", t_commit_fsync_failure_truncates_and_closes},
            {"crash_reported_then_truncated_keeps_synced_end", t_crash_reported_then_truncated_keeps_synced_end},
            {"no_space_closes_file", t_no_space_closes_file},
            {"no_space_for_the_commit_record_closes_file", t_no_space_for_the_commit_record_closes_file},
            {"failed_truncate_poisons_guard_and_disk", t_failed_truncate_poisons_guard_and_disk},
            {"writable_open_of_a_marked_file_is_poisoned", t_writable_open_of_a_marked_file_is_poisoned},
            {"read_only_open_of_a_marked_file_reports_poisoned", t_read_only_open_of_a_marked_file_reports_poisoned},
            {"unpoison_without_a_mark_is_ok", t_unpoison_without_a_mark_is_ok},
            {"unpoison_refuses_bad_arguments", t_unpoison_refuses_bad_arguments},
            {"unpoison_reports_a_failed_remove_as_io", t_unpoison_reports_a_failed_remove_as_io},
            {"unpoison_does_not_reset_a_guard", t_unpoison_does_not_reset_a_guard})
