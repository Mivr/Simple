#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"

static uint32_t refusal_in_tally(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->system == DEMO_TALLY && record->type == RAWFILE_EVENT && record->kind == EV_KIND_STEP_REFUSED) {
            return index;
        }
    }
    return EXIT_NOT_FOUND;
}

static void t_raw_write_into_handled_record_is_refused(ctest_t *test) {
    demo_load_ask cheating = exit_ask_of(0, VARIANT_CHEATING_COUNTER, 5);
    ev_step_refused refused;
    counts_add stored;
    uint32_t count;
    uint32_t refusal;
    uint32_t input;
    exit_reset();
    CHECK_EQ_I64(test, exit_open_app(&variant_raw_application, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, exit_push(&cheating), EVHOST_OK);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    evhost_close(&exit_host);
    count = exit_walk();
    CHECK(test, count != EXIT_NOT_FOUND);
    refusal = refusal_in_tally(count);
    CHECK(test, refusal != EXIT_NOT_FOUND);
    memcpy(&refused, exit_records[refusal].payload, sizeof refused);
    CHECK_EQ_U64(test, refused.reason, EV_REFUSED_SEAL_BROKEN);
    input = exit_find(count, DEMO_TALLY, exit_records[refusal].cause);
    CHECK(test, input != EXIT_NOT_FOUND && exit_records[input].type == RAWFILE_RECEIVED);
    memcpy(&stored, exit_records[input].payload, sizeof stored);
    CHECK_EQ_I64(test, stored.amount, 5);
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_TALLY, COUNTS_ADDED), 0);
    CHECK_EQ_I64(test, exit_open_app(&variant_raw_application, NULL), EVHOST_OK);
    evhost_close(&exit_host);
}

CTEST_SUITE("raw_write", {"raw_write_into_handled_record_is_refused", t_raw_write_into_handled_record_is_refused})
