#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"

static void t_stray_write_into_earlier_step_is_not_committed(ctest_t *test) {
    evhost_config config = exit_config(&variant_stray_application);
    demo_load_ask plain = exit_ask_of(0, 1, 5);
    demo_load_ask cheating = exit_ask_of(1, VARIANT_CHEATING_COUNTER, 5);
    exit_failed_run failed;
    uint32_t count;
    exit_reset();
    config.check_states = false;
    CHECK(test, cheating.label_bytes > 0);
    CHECK_EQ_I64(test, exit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, exit_push(&plain), EVHOST_OK);
    CHECK_EQ_I64(test, exit_push(&cheating), EVHOST_OK);
    exit_run_to_failure(&failed);
    CHECK_EQ_I64(test, failed.result, EVHOST_DAMAGED);
    CHECK(test, !evhost_is_open(&exit_host));
    CHECK_EQ_U64(test, failed.steps_after, failed.steps_before);
    CHECK_EQ_U64(test, failed.file_size, failed.synced_before);
    CHECK_EQ_I64(test, exit_open(&config, NULL), EVHOST_OK);
    count = exit_walk();
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_KIOSK, DESK_ASK), 2);
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_TALLY, COUNTS_ADD), 0);
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_TALLY, COUNTS_ADDED), 0);
    evhost_close(&exit_host);
}

CTEST_SUITE("stray_write", {"stray_write_into_earlier_step_is_not_committed",
                            t_stray_write_into_earlier_step_is_not_committed})
