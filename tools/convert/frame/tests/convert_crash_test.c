#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum { PERSON = 51, NOW = 11000, STEPS_MAX = 200 };

static unsigned char expected[KIT_FILE_MAX];
static unsigned char found[KIT_FILE_MAX];
static unsigned char kept[KIT_FILE_MAX];
static uint64_t expected_size;

static void some_groups(void) {
    uint32_t corr;
    kit_log_note(OLD_NOTE, 0, 1, 0);
    corr = (uint32_t)convert_frame_kit_log_called(PERSON, NOW);
    kit_log_note(OLD_NOTE, corr, 2, 0);
    kit_log_note(OLD_POST, corr, 3, 0);
    kit_log_note(OLD_POST, 0, 4, 0);
}

static bool fresh_log(void) {
    bool ready = convert_frame_kit_reset();
    kit_map.figures = true;
    some_groups();
    return ready && kit_log_store();
}

static uint64_t clean_run(ctest_t *test) {
    static convert_report report;
    static convert_config config;
    CHECK(test, fresh_log());
    config = convert_frame_kit_config();
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_OK);
    CHECK(test, kit_file(&kit_new_fs, kit_out_name(), expected, &expected_size));
    return simfs_steps(&kit_new_fs);
}

static convert_rc crashed_run(uint64_t step) {
    simfs_fault_t fault = {SIMFS_FAULT_DIE, step};
    static convert_config config;
    config = convert_frame_kit_config();
    static convert_report report;
    convert_rc result;
    if (!fresh_log() || !simfs_fault(&kit_new_fs, &fault)) return CONVERT_ARG;
    result = kit_convert_with(&config, &report);
    simfs_revive(&kit_new_fs);
    return result;
}

static bool temporary_refused_or_whole(void) {
    static evreplay_report report;
    evreplay_rc result;
    if (!kit_exists(&kit_new_fs, kit_name("events.part1"))) return true;
    result = kit_replay(kit_name("events.part1"), false, &report);
    return result == EVREPLAY_IMPORT || result == EVREPLAY_SAME;
}

static void t_a_crash_at_every_write_point_leaves_no_output(ctest_t *test) {
    uint64_t steps = clean_run(test);
    uint64_t whole = 0;
    CHECK(test, steps > 10 && steps < STEPS_MAX);
    for (uint64_t step = 1; step <= steps; step++) {
        uint64_t size = 0;
        CHECK(test, crashed_run(step) != CONVERT_OK);
        CHECK(test, temporary_refused_or_whole());
        if (!kit_exists(&kit_new_fs, kit_out_name())) continue;
        CHECK(test, kit_file(&kit_new_fs, kit_out_name(), found, &size));
        CHECK_EQ_MEM(test, found, size, expected, expected_size);
        whole++;
    }
    CHECK_EQ_U64(test, whole, 3);
}

static uint64_t torn_crash(uint64_t steps) {
    for (uint64_t step = 1; step <= steps; step++) {
        static evreplay_report report;
        if (crashed_run(step) == CONVERT_OK || !kit_exists(&kit_new_fs, kit_name("events.part1"))) continue;
        if (kit_replay(kit_name("events.part1"), false, &report) != EVREPLAY_IMPORT) continue;
        if (report.torn_bytes > 0 && report.imported > 0) return step;
    }
    return 0;
}

static void t_a_rerun_never_opens_an_earlier_temporary_file(ctest_t *test) {
    uint64_t kept_size = 0;
    uint64_t size = 0;
    static convert_report report;
    static convert_config config;
    CHECK(test, torn_crash(clean_run(test)) > 0);
    CHECK(test, kit_file(&kit_new_fs, kit_name("events.part1"), kept, &kept_size));
    config = convert_frame_kit_config();
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_OK);
    CHECK_EQ_STR(test, report.temporary, "events.part2");
    CHECK(test, kit_file(&kit_new_fs, kit_name("events.part1"), found, &size));
    CHECK_EQ_MEM(test, found, size, kept, kept_size);
    CHECK(test, !kit_exists(&kit_new_fs, kit_name("events.part1.cut")));
    CHECK(test, !kit_exists(&kit_new_fs, kit_name("events.part2")));
    CHECK(test, convert_frame_kit_read(kit_out_name()) > 2);
    CHECK(test, kit_file(&kit_new_fs, kit_out_name(), found, &size));
    CHECK_EQ_U64(test, size, expected_size);
}

CTEST_SUITE("convert_crash",
            {"a_crash_at_every_write_point_leaves_no_output", t_a_crash_at_every_write_point_leaves_no_output},
            {"a_rerun_never_opens_an_earlier_temporary_file", t_a_rerun_never_opens_an_earlier_temporary_file})
