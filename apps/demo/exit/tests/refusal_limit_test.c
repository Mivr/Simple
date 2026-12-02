#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"

enum { LOW_REFUSAL_LIMIT = 2, REFUSING_ASKS = 3 };

static uint32_t tally_refusals_delivered(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        const exit_delivery *seen = &exit_outlet.seen[index];
        if (seen->system == DEMO_TALLY && seen->kind == EV_KIND_STEP_REFUSED && !seen->again) found++;
    }
    return found;
}

static void t_refusal_limit_stops_host(ctest_t *test) {
    evhost_config config = exit_config(&variant_undeclared_application);
    exit_failed_run failed;
    uint32_t count;
    exit_reset();
    config.refusal_limit = LOW_REFUSAL_LIMIT;
    CHECK_EQ_I64(test, exit_open(&config, NULL), EVHOST_OK);
    for (uint32_t request = 0; request < REFUSING_ASKS; request++) {
        demo_load_ask ask = exit_ask_of(request, VARIANT_REFUSING_COUNTER, 5);
        CHECK_EQ_I64(test, exit_push(&ask), EVHOST_OK);
    }
    exit_run_to_failure(&failed);
    CHECK_EQ_I64(test, failed.result, EVHOST_REFUSALS);
    CHECK(test, !evhost_is_open(&exit_host));
    CHECK(test, exit_lock_free());
    count = exit_walk();
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_TALLY, EV_KIND_STEP_REFUSED), LOW_REFUSAL_LIMIT);
    CHECK_EQ_U64(test, tally_refusals_delivered(), LOW_REFUSAL_LIMIT);
    CHECK_EQ_U64(test, failed.file_size, exit_records[count - 1u].offset + exit_records[count - 1u].size + 40u);
}

CTEST_SUITE("refusal_limit", {"refusal_limit_stops_host", t_refusal_limit_stops_host})
