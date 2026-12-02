#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"

static uint32_t kind_delivered(uint16_t kind, bool opening) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        if (exit_outlet.seen[index].kind == kind && exit_outlet.seen[index].opening == opening) found++;
    }
    return found;
}

static uint32_t waiting_in_last_group(void) {
    uint32_t count = exit_walk();
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (exit_records[index].group == exit_records[count - 1u].group && exit_records[index].kind == DESK_WAITING) found++;
    }
    return found;
}

static void one_more_ask_in_one_group(ctest_t *test, uint32_t request) {
    demo_load_ask ask = exit_ask_of(request, 1, 1);
    CHECK_EQ_I64(test, exit_push(&ask), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&exit_host, NULL), EVHOST_OK);
    evhost_close(&exit_host);
    CHECK_EQ_U64(test, waiting_in_last_group(), 1);
}

static void t_outlet_set_of_the_file_limits_redelivery(ctest_t *test) {
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    one_more_ask_in_one_group(test, 61);
    exit_driver_clear();
    CHECK_EQ_I64(test, exit_open_app(&variant_waiting_outlet_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kind_delivered(DESK_WAITING, true), 0);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    one_more_ask_in_one_group(test, 62);
    CHECK_EQ_U64(test, kind_delivered(DESK_WAITING, false), 1);
    exit_driver_clear();
    CHECK_EQ_I64(test, exit_open_app(&variant_waiting_outlet_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kind_delivered(DESK_WAITING, true), 1);
    evhost_close(&exit_host);
}

CTEST_SUITE("outlet_set", {"outlet_set_of_the_file_limits_redelivery", t_outlet_set_of_the_file_limits_redelivery})
