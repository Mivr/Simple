#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { PAYLOAD_AT = 48, TOTAL_AT = PAYLOAD_AT + 8 };

static evreplay_report report;

static evreplay_rc replay_window(uint64_t from, uint64_t end) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    config.verify_from = from;
    config.verify_to = end;
    return replay_kit_replay(&config, &report);
}

static bool changed_file(rawfile_record *added) {
    if (!kit_clean_file()) return false;
    if (!kit_find_record((kit_wanted){RAWFILE_EVENT, TALLY + 1u, COUNT_ADDED, 1}, added)) return false;
    return kit_seal_change(added->offset + TOTAL_AT + 2u, 0x40);
}

static void t_a_change_is_compared_in_the_window_where_its_step_starts(ctest_t *test) {
    rawfile_record added;
    CHECK(test, changed_file(&added));
    CHECK(test, added.group > 0);
    CHECK_EQ_I64(test, replay_window(0, added.group), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.offset, added.offset);
    CHECK_EQ_U64(test, report.byte, TOTAL_AT + 2u);
}

static void t_outside_that_window_a_change_still_fails_its_link(ctest_t *test) {
    rawfile_record added;
    CHECK(test, changed_file(&added));
    CHECK_EQ_I64(test, replay_window(added.group, 0), EVREPLAY_LINK);
    CHECK_EQ_I64(test, replay_window(added.group + 1u, 0), EVREPLAY_LINK);
}

static void t_two_windows_verify_every_step_once(ctest_t *test) {
    rawfile_record added;
    uint64_t whole;
    uint64_t first;
    uint64_t records;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, TALLY + 1u, COUNT_ADDED, 1}, &added));
    CHECK_EQ_I64(test, replay_window(0, 0), EVREPLAY_SAME);
    whole = report.steps;
    records = report.records;
    CHECK(test, whole > 1);
    CHECK_EQ_I64(test, replay_window(0, added.group), EVREPLAY_SAME);
    first = report.steps;
    CHECK_EQ_U64(test, report.records, records);
    CHECK_EQ_I64(test, replay_window(added.group, 0), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.records, records);
    CHECK(test, first > 0 && report.steps > 0);
    CHECK_EQ_U64(test, first + report.steps, whole);
}

CTEST_SUITE("evreplay_window",
            {"a_change_is_compared_in_the_window_where_its_step_starts",
             t_a_change_is_compared_in_the_window_where_its_step_starts},
            {"outside_that_window_a_change_still_fails_its_link", t_outside_that_window_a_change_still_fails_its_link},
            {"two_windows_verify_every_step_once", t_two_windows_verify_every_step_once})
