#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

static void t_every_number_opens_in_every_system_and_scope(ctest_t *test) {
    for (uint16_t number = 1; number <= CALL_UNWRAP_COUNT; number++) {
        for (uint16_t scope = 1; scope <= EV_SCOPE_LAST_SUBSYSTEM; scope++) {
            CHECK(test, call_bench_open(number, number, scope));
        }
    }
}

static void t_unwrap_emits_asked(ctest_t *test) {
    call_request request = call_bench_envelope(3, 2, 0);
    request.args_bytes = 2;
    CHECK(test, call_bench_open(3, 3, 2));
    CHECK_EQ_I64(test, call_bench_send(&request, "{}", 2), EVTEST_OK);
    CHECK(test, call_bench_is_asked(&request, "{}", 2));
}

CTEST_SUITE("call_wiring", {"every_number_opens_in_every_system_and_scope", t_every_number_opens_in_every_system_and_scope},
            {"unwrap_emits_asked", t_unwrap_emits_asked})
