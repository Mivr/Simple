#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

static void t_the_module_handles_go_and_reads_outside_venue(ctest_t *test) {
    const ev_handler *handler = &d1_request_module.handlers[0];
    CHECK(test, strcmp(d1_request_module.name, "d1.request") == 0);
    CHECK_EQ_U64(test, d1_request_module.handler_count, 1);
    CHECK_EQ_U64(test, handler->kind, D1_OUTCALL_GO);
    CHECK_EQ_U64(test, handler->least, sizeof(outcall_go));
    CHECK_EQ_U64(test, handler->emit_count, 2);
    CHECK_EQ_U64(test, handler->emits[0].kind, D1_OUTCALL_REQUEST);
    CHECK_EQ_U64(test, handler->emits[0].most, 1);
    CHECK_EQ_U64(test, handler->emits[1].kind, D1_OUTCALL_RESULT);
    CHECK_EQ_U64(test, handler->emits[1].most, 1);
    CHECK_EQ_U64(test, d1_request_module.read_count, 1);
    CHECK(test, strcmp(d1_request_module.reads[0].selector, "outside.venue") == 0);
    CHECK_EQ_U64(test, d1_request_module.reads[0].bytes, sizeof(outside_venue_venue));
    CHECK_EQ_U64(test, d1_request_module.selector_count, 0);
    CHECK_EQ_U64(test, d1_request_module.state_bytes, 0);
}

static void t_the_scratch_holds_the_work(ctest_t *test) {
    CHECK(test, d1_request_module.scratch_bytes > 0);
    CHECK(test, d1_request_module.scratch_bytes <= sizeof(d1_request_scratch));
    CHECK_EQ_U64(test, sizeof(d1_request_scratch), D1_REQUEST_SCRATCH_BYTES);
}

static void t_constants_are_the_contract_values(ctest_t *test) {
    CHECK_EQ_U64(test, D1_REQUEST_SERVICE, 1);
    CHECK_EQ_U64(test, D1_REQUEST_MISSING_PAGE, 128);
    CHECK_EQ_U64(test, D1_REQUEST_KEY_TEXT_BYTES, 23);
    CHECK_EQ_U64(test, D1_REQUEST_TOKEN_RAW_BYTES, 18);
    CHECK_EQ_U64(test, D1_REQUEST_TOKEN_TEXT_BYTES, 24);
    CHECK_EQ_U64(test, D1_REQUEST_ARRIVAL_MAX, 1799);
}

static void t_the_module_opens_in_the_bench_beside_outside_venue(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, d1_request_bench_open());
    CHECK(test, evtest_state(&d1_request_bench_kit()->bench, "outside.venue", &bytes) == d1_request_bench_venue());
    CHECK_EQ_U64(test, bytes, sizeof(outside_venue_venue));
}

static void t_a_go_gives_exactly_one_output_and_folds_nothing(ctest_t *test) {
    d1_arg_page page;
    static outside_venue_venue before;
    memset(&page, 0, sizeof page);
    CHECK(test, d1_request_bench_open() && fx_mirror(fx_resv_a, fx_event_a, RESERVATIONS_STATUS_ACTIVE));
    memcpy(&before, d1_request_bench_venue(), sizeof before);
    CHECK(test, d1_request_bench_go(D1_OP_EVENTS, &page) == EVTEST_OK);
    CHECK_EQ_U64(test, d1_request_bench_outputs(), 1);
    CHECK(test, d1_request_bench_go(0, &page) == EVTEST_OK);
    CHECK_EQ_U64(test, d1_request_bench_outputs(), 1);
    CHECK(test, memcmp(&before, d1_request_bench_venue(), sizeof before) == 0);
}

CTEST_SUITE("d1_request_module",
            {"the_module_handles_go_and_reads_outside_venue", t_the_module_handles_go_and_reads_outside_venue},
            {"the_scratch_holds_the_work", t_the_scratch_holds_the_work},
            {"constants_are_the_contract_values", t_constants_are_the_contract_values},
            {"the_module_opens_in_the_bench_beside_outside_venue", t_the_module_opens_in_the_bench_beside_outside_venue},
            {"a_go_gives_exactly_one_output_and_folds_nothing", t_a_go_gives_exactly_one_output_and_folds_nothing})
