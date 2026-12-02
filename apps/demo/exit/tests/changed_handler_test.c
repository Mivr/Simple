#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"

static uint32_t first_tally_added(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->type == RAWFILE_EVENT && record->system == DEMO_TALLY && record->kind == COUNTS_ADDED) return index;
    }
    return EXIT_NOT_FOUND;
}

static void t_replay_finds_changed_handler(ctest_t *test) {
    evreplay_report report;
    uint32_t added;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    evhost_close(&exit_host);
    added = first_tally_added(exit_walk());
    CHECK(test, added != EXIT_NOT_FOUND);
    CHECK_EQ_I64(test, exit_replay(&demo_application, false, &report), EVREPLAY_SAME);
    CHECK_EQ_I64(test, exit_replay(&variant_plus_one_application, false, &report), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.system, DEMO_TALLY);
    CHECK_EQ_U64(test, report.offset, exit_records[added].offset);
    CHECK_EQ_U64(test, report.byte, RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + 8u);
}

CTEST_SUITE("changed_handler", {"replay_finds_changed_handler", t_replay_finds_changed_handler})
