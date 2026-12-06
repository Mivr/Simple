#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"

enum {
    OLD_END = 64 + 2 * (FIXTURE_EVENT_BYTES + 40),
    TORN = FIXTURE_EVENT_BYTES + 20,
    SAVE_STEPS = 3 + 2,
    CUT_STEPS = 2,
    COMMIT_STEPS = 2 + 2,
    ALL_STEPS = SAVE_STEPS + CUT_STEPS + COMMIT_STEPS,
    HEAD_APPEND = 1,
    BYTES_APPEND = 2
};

typedef struct crash_seen {
    rawfile_rc opened;
    rawfile_rc committed;
    rawfile_rc reopened;
    bool kept_after_crash;
    bool kept_after_reopen;
    bool poisoned;
    uint32_t copies;
    uint64_t torn_after;
} crash_seen;

static rawfile g_file;
static fixture_visits g_visits;
static side_walk g_walk;
static tear_state g_tear;
static _Alignas(8) unsigned char g_tail[256];

static core_str_t side_name(void) {
    return core_str_from_cstr("events.cut");
}

static bool keeps(void) {
    return side_keeps_every_byte(fixture_port(), fixture_name(), side_name());
}

static rawfile_rc open_with(ports_kfs_t files, rawfile_guard *guard, rawfile_opened *opened) {
    rawfile_open_args args = fixture_args(guard, &g_visits);
    args.files = files;
    g_visits.count = 0;
    return rawfile_open(&g_file, &args, opened);
}

static rawfile_rc reopen(rawfile_opened *opened) {
    rawfile_guard fresh = {false};
    return open_with(fixture_port(), &fresh, opened);
}

static bool make_torn_file(void) {
    if (!fixture_start() || !fixture_make_file(&g_file, 2, 1)) return false;
    if (fixture_put_events(g_tail, sizeof g_tail, 3, 2) == 0) return false;
    return fixture_append_raw(g_tail, TORN) && side_snapshot(fixture_port(), fixture_name());
}

static void after_revive(crash_seen *seen) {
    rawfile_opened opened;
    seen->kept_after_crash = simfs_revive(fixture_fs()) && keeps();
    seen->reopened = reopen(&opened);
    seen->kept_after_reopen = keeps();
    seen->copies = side_read(fixture_port(), side_name(), &g_walk) ? side_copies(&g_walk, OLD_END, TORN) : 0;
    seen->torn_after = reopen(&opened) == RAWFILE_OK ? opened.torn_bytes : UINT64_MAX;
}

static void run_dying_at(uint64_t step, crash_seen *seen) {
    static rawfile_guard guard;
    rawfile_opened opened;
    memset(seen, 0, sizeof *seen);
    guard.poisoned = false;
    if (!make_torn_file() || !fixture_fault(SIMFS_FAULT_DIE, step)) return;
    seen->opened = open_with(fixture_port(), &guard, &opened);
    seen->committed = seen->opened == RAWFILE_OK ? fixture_commit(&g_file, 3, 2) : RAWFILE_CLOSED;
    seen->poisoned = guard.poisoned;
    after_revive(seen);
}

static rawfile_rc expected_open(uint64_t step) {
    if (step <= SAVE_STEPS) return RAWFILE_UNSAVED;
    return step <= SAVE_STEPS + CUT_STEPS ? RAWFILE_IO : RAWFILE_OK;
}

static void check_dying_at(ctest_t *test, uint64_t step, const crash_seen *seen) {
    CHECK_EQ_U64(test, seen->opened, expected_open(step));
    CHECK_EQ_U64(test, seen->committed, step > SAVE_STEPS + CUT_STEPS ? RAWFILE_IO : RAWFILE_CLOSED);
    CHECK_EQ_U64(test, seen->poisoned, step > SAVE_STEPS);
    CHECK(test, seen->kept_after_crash);
    CHECK_EQ_U64(test, seen->reopened, RAWFILE_OK);
    CHECK(test, seen->kept_after_reopen);
    CHECK(test, seen->copies == 1 || seen->copies == 2);
    CHECK_EQ_U64(test, seen->torn_after, 0);
}

static void t_crash_at_every_step_of_a_cut_keeps_every_byte(ctest_t *test) {
    crash_seen seen;
    uint32_t duplicates = 0;
    for (uint64_t step = 1; step <= ALL_STEPS; step++) {
        run_dying_at(step, &seen);
        check_dying_at(test, step, &seen);
        duplicates += seen.copies == 2;
    }
    CHECK(test, duplicates > 0);
    run_dying_at(ALL_STEPS + 1, &seen);
    CHECK_EQ_U64(test, seen.opened, RAWFILE_OK);
    CHECK_EQ_U64(test, seen.committed, RAWFILE_OK);
    CHECK_EQ_U64(test, seen.copies, 1);
}

static bool tear_fails_closed(uint32_t append, uint32_t torn) {
    static rawfile_guard guard;
    simfs_fault_t tear = {SIMFS_FAULT_TORN_APPEND, torn};
    simfs_fault_t die = {SIMFS_FAULT_DIE, 2};
    rawfile_opened opened;
    guard.poisoned = false;
    if (!make_torn_file()) return false;
    if (open_with(tear_port(&g_tear, append, tear, die), &guard, &opened) != RAWFILE_UNSAVED) return false;
    return !guard.poisoned && g_tear.appends == append;
}

static bool tear_and_reopen(uint32_t append, uint32_t torn, uint64_t *saved_at) {
    rawfile_opened opened;
    if (!tear_fails_closed(append, torn) || !simfs_revive(fixture_fs()) || !keeps()) return false;
    if (fixture_size() != OLD_END + TORN || reopen(&opened) != RAWFILE_OK || !opened.saved) return false;
    *saved_at = opened.saved_at;
    return keeps() && side_read(fixture_port(), side_name(), &g_walk);
}

static bool one_whole_after(uint64_t torn_bytes, uint64_t saved_at) {
    if (saved_at != torn_bytes || g_walk.count != 1 || g_walk.skipped != torn_bytes) return false;
    return g_walk.records[0].start == torn_bytes && side_copies(&g_walk, OLD_END, TORN) == 1;
}

static void t_torn_side_record_is_followed_by_a_whole_one(ctest_t *test) {
    uint32_t right = 0;
    uint64_t saved_at = 0;
    for (uint32_t torn = 0; torn < SIDE_HEAD_BYTES; torn++) {
        right += tear_and_reopen(HEAD_APPEND, torn, &saved_at) && one_whole_after(torn, saved_at);
    }
    CHECK_EQ_U64(test, right, SIDE_HEAD_BYTES);
    right = 0;
    for (uint32_t torn = 0; torn < TORN; torn++) {
        right += tear_and_reopen(BYTES_APPEND, torn, &saved_at) && one_whole_after(SIDE_HEAD_BYTES + torn, saved_at);
    }
    CHECK_EQ_U64(test, right, TORN);
}

CTEST_SUITE("rawfile_cut_crash",
            {"crash_at_every_step_of_a_cut_keeps_every_byte", t_crash_at_every_step_of_a_cut_keeps_every_byte},
            {"torn_side_record_is_followed_by_a_whole_one", t_torn_side_record_is_followed_by_a_whole_one})
