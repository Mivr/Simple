#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { FILE_COPY_BYTES = 256 * 1024, ANSWER_TOTAL_AT = RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES };

static exit_states hosted;
static exit_states replayed;
static unsigned char file_copy[FILE_COPY_BYTES];

static uint32_t inputs_in(uint32_t count) {
    uint32_t inputs = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->type == RAWFILE_RECEIVED || (record->type == RAWFILE_EVENT && record->cause == 0)) inputs++;
    }
    return inputs;
}

static void t_replay_of_clean_run_is_same(ctest_t *test) {
    evreplay_report report;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    CHECK(test, exit_host_states(&exit_host, &hosted));
    evhost_close(&exit_host);
    count = exit_walk();
    CHECK_EQ_I64(test, exit_replay(&demo_application, false, &report), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, inputs_in(count));
    CHECK_EQ_U64(test, report.steps, EXIT_ASKS + 2u + exit_count_kind(count, DEMO_KIOSK, DESK_WAITING) * 2u + 1u);
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK_EQ_U64(test, report.unrouted, 0);
    CHECK_EQ_U64(test, report.imported, 0);
    CHECK_EQ_U64(test, report.torn_bytes, 0);
    CHECK(test, exit_replay_states(exit_replayed(), &replayed));
    CHECK_EQ_U64(test, exit_states_differ(&hosted, &replayed), 0);
}

static uint32_t first_added_answer(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (exit_records[index].kind != DESK_ANSWER || exit_records[index].type != RAWFILE_EVENT) continue;
        if (exit_answer_payload(&exit_records[index]).outcome == DESK_OUTCOME_ADDED) return index;
    }
    return EXIT_NOT_FOUND;
}

static void t_replay_check_changed_byte_is_caught(ctest_t *test) {
    evreplay_report report;
    uint64_t size = 0;
    uint32_t answer;
    uint64_t record_at;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    evhost_close(&exit_host);
    answer = first_added_answer(exit_walk());
    CHECK(test, answer != EXIT_NOT_FOUND);
    CHECK(test, exit_file_read(file_copy, sizeof file_copy, &size));
    record_at = exit_records[answer].offset;
    file_copy[record_at + ANSWER_TOTAL_AT] = (unsigned char)(file_copy[record_at + ANSWER_TOTAL_AT] ^ 0x04u);
    CHECK(test, rawfile_seal(file_copy + record_at, exit_records[answer].size));
    CHECK(test, exit_file_write(file_copy, size));
    CHECK_EQ_I64(test, exit_replay(&demo_application, false, &report), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.system, DEMO_KIOSK);
    CHECK_EQ_U64(test, report.offset, record_at);
    CHECK_EQ_U64(test, report.byte, ANSWER_TOTAL_AT);
}

CTEST_SUITE("replay_same", {"replay_of_clean_run_is_same", t_replay_of_clean_run_is_same},
            {"replay_check_changed_byte_is_caught", t_replay_check_changed_byte_is_caught})
