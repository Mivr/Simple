#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"

static void t_the_module_handles_go_and_reads_viva_config(ctest_t *test) {
    const ev_handler *handler = &viva_request_module.handlers[0];
    CHECK(test, strcmp(viva_request_module.name, "viva.request") == 0);
    CHECK_EQ_U64(test, viva_request_module.handler_count, 1);
    CHECK_EQ_U64(test, handler->kind, VIVA_OUTCALL_GO);
    CHECK_EQ_U64(test, handler->least, sizeof(outcall_go));
    CHECK_EQ_U64(test, handler->emit_count, 2);
    CHECK_EQ_U64(test, handler->emits[0].kind, VIVA_OUTCALL_REQUEST);
    CHECK_EQ_U64(test, handler->emits[0].most, 1);
    CHECK_EQ_U64(test, handler->emits[1].kind, VIVA_OUTCALL_RESULT);
    CHECK_EQ_U64(test, handler->emits[1].most, 1);
    CHECK_EQ_U64(test, viva_request_module.read_count, 1);
    CHECK(test, strcmp(viva_request_module.reads[0].selector, "viva.config") == 0);
    CHECK_EQ_U64(test, viva_request_module.reads[0].bytes, sizeof(viva_parse_config));
    CHECK_EQ_U64(test, viva_request_module.selector_count, 0);
    CHECK_EQ_U64(test, viva_request_module.state_bytes, 0);
}

static void t_the_scratch_holds_the_work(ctest_t *test) {
    CHECK(test, viva_request_module.scratch_bytes > 0);
    CHECK(test, viva_request_module.scratch_bytes <= sizeof(viva_request_scratch));
    CHECK_EQ_U64(test, sizeof(viva_request_scratch), VIVA_REQUEST_SCRATCH_BYTES);
}

static void t_constants_are_the_old_builders_and_viva_parses(ctest_t *test) {
    CHECK_EQ_U64(test, VIVA_REQUEST_SERVICE, 1);
    CHECK_EQ_U64(test, VIVA_REQUEST_SEARCH_PAGE_ROWS, VIVA_PARSE_TXN_PAGE_ROWS);
    CHECK_EQ_U64(test, VIVA_REQUEST_UTC_OFFSET_S, VIVA_PARSE_UTC_OFFSET_S);
    CHECK_EQ_U64(test, VIVA_REQUEST_DEFAULT_HISTORY_S, VIVA_PARSE_DEFAULT_HISTORY_S);
    CHECK_EQ_U64(test, VIVA_REQUEST_START_SECOND_OF_DAY, VIVA_PARSE_START_SECOND_OF_DAY);
    CHECK_EQ_U64(test, VIVA_REQUEST_START_WINDOW_S, VIVA_PARSE_START_WINDOW_S);
    CHECK_EQ_U64(test, VIVA_REQUEST_WINDOW_LIMIT_S, VIVA_PARSE_WINDOW_LIMIT_S);
    CHECK_EQ_U64(test, VIVA_REQUEST_LOCAL_TEXT_BYTES, 19);
    CHECK_EQ_U64(test, VIVA_REQUEST_OFFSET_TEXT_BYTES, 25);
}

static void t_the_module_opens_in_the_bench_beside_viva_parse(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, viva_request_bench_open());
    CHECK(test, evtest_state(&viva_request_bench_kit()->bench, "viva.config", &bytes) == viva_request_bench_config());
    CHECK_EQ_U64(test, bytes, sizeof(viva_parse_config));
}

static void t_a_go_gives_exactly_one_output_and_folds_nothing(ctest_t *test) {
    viva_arg arg = viva_request_bench_arg(BENCH_WINTER_NOW);
    viva_parse_config before;
    CHECK(test, viva_request_bench_open());
    before = *viva_request_bench_config();
    for (uint16_t operation = 0; operation <= VIVA_OP_TOKEN + 1; operation++) {
        CHECK(test, viva_request_bench_go(operation, &arg) == EVTEST_OK);
        CHECK_EQ_U64(test, viva_request_bench_outputs(), 1);
    }
    CHECK(test, memcmp(&before, viva_request_bench_config(), sizeof before) == 0);
}

static void t_the_start_day_is_the_one_viva_parse_reads(ctest_t *test) {
    viva_parse_config config;
    int64_t start = 0;
    CHECK(test, viva_request_bench_open());
    memset(&config, 0, sizeof config);
    config.start_set = 1;
    config.start_day = BENCH_OCTOBER_FIRST;
    bench_set_config(&config);
    CHECK(test, viva_request_start_utc(viva_request_bench_config(), BENCH_WINTER_NOW, &start));
    CHECK_EQ_I64(test, start, 1790845200);
}

CTEST_SUITE("viva_request_module",
            {"the_module_handles_go_and_reads_viva_config", t_the_module_handles_go_and_reads_viva_config},
            {"the_scratch_holds_the_work", t_the_scratch_holds_the_work},
            {"constants_are_the_old_builders_and_viva_parses", t_constants_are_the_old_builders_and_viva_parses},
            {"the_module_opens_in_the_bench_beside_viva_parse", t_the_module_opens_in_the_bench_beside_viva_parse},
            {"a_go_gives_exactly_one_output_and_folds_nothing", t_a_go_gives_exactly_one_output_and_folds_nothing},
            {"the_start_day_is_the_one_viva_parse_reads", t_the_start_day_is_the_one_viva_parse_reads})
