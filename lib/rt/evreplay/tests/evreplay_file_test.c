#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { TORN_BYTES = 104 };

static evreplay_report report;
static unsigned char before[KIT_FILE_MAX];
static unsigned char after[KIT_FILE_MAX];

static evreplay_rc replay_with(const ev_application *application) {
    evreplay_config config = evreplay_kit_config(application);
    return replay_kit_replay(&config, &report);
}

static void check_untouched(ctest_t *test, const ev_application *application, evreplay_rc expected) {
    uint64_t steps = simfs_steps(replay_kit_fs());
    uint64_t size_before = 0;
    uint64_t size_after = 0;
    CHECK(test, kit_file_bytes(before, sizeof before, &size_before));
    CHECK_EQ_I64(test, replay_with(application), expected);
    CHECK_EQ_U64(test, simfs_steps(replay_kit_fs()), steps);
    CHECK(test, kit_file_bytes(after, sizeof after, &size_after));
    CHECK_EQ_MEM(test, before, size_before, after, size_after);
}

static void t_the_file_is_never_written(ctest_t *test) {
    unsigned char torn[TORN_BYTES];
    memset(torn, 0, sizeof torn);
    torn[8] = 0x11;
    CHECK(test, kit_clean_file());
    check_untouched(test, &replay_app, EVREPLAY_SAME);
    check_untouched(test, &replay_app_skewed, EVREPLAY_DIFFERENT);
    check_untouched(test, &replay_app_broken, EVREPLAY_WIRING);
    CHECK(test, kit_file_append(torn, sizeof torn));
    check_untouched(test, &replay_app, EVREPLAY_SAME);
    CHECK(test, kit_mark_poison());
    check_untouched(test, &replay_app, EVREPLAY_SAME);
    CHECK(test, kit_raw_change(RAWFILE_HEADER_BYTES + 20, 0x01));
    check_untouched(test, &replay_app, EVREPLAY_CORRUPT);
}

static void t_a_poison_mark_does_not_stop_it(ctest_t *test) {
    static kit_model model;
    uint64_t steps;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_mark_poison());
    steps = simfs_steps(replay_kit_fs());
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK(test, kit_mark_exists());
    CHECK_EQ_U64(test, simfs_steps(replay_kit_fs()), steps);
    CHECK(test, !evreplay_kit_guard()->poisoned);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, evreplay_kit_states_match(&model));
}

static void t_a_torn_tail_is_reported(ctest_t *test) {
    unsigned char torn[TORN_BYTES];
    uint64_t size;
    memset(torn, 0xC3, sizeof torn);
    CHECK(test, kit_clean_file());
    CHECK(test, kit_file_append(torn, sizeof torn));
    size = replay_kit_file_size();
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.torn_bytes, TORN_BYTES);
    CHECK_EQ_U64(test, replay_kit_file_size(), size);
    CHECK_EQ_U64(test, report.pending, 0);
}

CTEST_SUITE("evreplay_file", {"the_file_is_never_written", t_the_file_is_never_written},
            {"a_poison_mark_does_not_stop_it", t_a_poison_mark_does_not_stop_it},
            {"a_torn_tail_is_reported", t_a_torn_tail_is_reported})
