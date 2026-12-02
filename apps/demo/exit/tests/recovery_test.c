#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { FILE_COPY_BYTES = 256 * 1024 };

static exit_states live;
static exit_states recovered;
static exit_states opened;
static exit_states folded;
static bool captured;
static _Alignas(8) unsigned char file_copy[FILE_COPY_BYTES];

static void capture_at_redelivery(const evhost_delivery *delivery) {
    if (captured || !delivery->again) return;
    captured = exit_host_states(&exit_host, &recovered);
}

static void reopen_capturing(ctest_t *test) {
    captured = false;
    exit_outlet.inside = capture_at_redelivery;
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    exit_outlet.inside = NULL;
    CHECK(test, captured);
}

static void t_recovery_matches_live_state(ctest_t *test) {
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    CHECK(test, exit_host_states(&exit_host, &live));
    evhost_close(&exit_host);
    reopen_capturing(test);
    CHECK_EQ_U64(test, exit_states_differ(&live, &recovered), 0);
    CHECK_EQ_MEM(test, &live, sizeof live, &recovered, sizeof recovered);
    CHECK(test, exit_host_states(&exit_host, &opened));
    exit_fold(exit_walk(), &folded);
    CHECK_EQ_U64(test, exit_states_differ(&opened, &folded), 0);
    CHECK_EQ_U64(test, opened.roster.presents[0], live.roster.presents[0] + 1u);
    CHECK_EQ_U64(test, opened.next_seq[0], live.next_seq[0] + 2u);
    CHECK_EQ_U64(test, opened.next_seq[1], live.next_seq[1] + 2u);
}

static uint32_t last_answer(uint32_t count) {
    for (uint32_t index = count; index > 0; index--) {
        if (exit_records[index - 1u].kind == DESK_ANSWER && exit_records[index - 1u].type == RAWFILE_EVENT) return index - 1u;
    }
    return EXIT_NOT_FOUND;
}

static void t_recovery_check_resealed_change_is_caught(ctest_t *test) {
    uint64_t size = 0;
    uint32_t unused_request = 250;
    uint32_t answer;
    uint64_t record_at;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    CHECK(test, exit_host_states(&exit_host, &live));
    evhost_close(&exit_host);
    answer = last_answer(exit_walk());
    CHECK(test, answer != EXIT_NOT_FOUND);
    CHECK(test, exit_file_read(file_copy, sizeof file_copy, &size));
    record_at = exit_records[answer].offset;
    memcpy(file_copy + record_at + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + offsetof(desk_answer, request), &unused_request,
           sizeof unused_request);
    CHECK(test, rawfile_seal(file_copy + record_at, exit_records[answer].size));
    CHECK(test, exit_file_write(file_copy, size));
    reopen_capturing(test);
    CHECK(test, exit_states_differ(&live, &recovered) != 0);
}

CTEST_SUITE("recovery", {"recovery_matches_live_state", t_recovery_matches_live_state},
            {"recovery_check_resealed_change_is_caught", t_recovery_check_resealed_change_is_caught})
