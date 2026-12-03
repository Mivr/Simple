#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/mod/endpoints/tests/endpoints_rows.h"
#include "lib/mod/endpoints/tests/endpoints_twin.h"

enum { EXTREMES = 9 };

static bench_record record;
static endpoints_state preset;
static endpoints_state kept;

static const declare_tool lamp = {.name = "switch_lamp", .title = "Lamp", .description = "On.", .schema = "{}"};
static const declare_family garden = {.name = "garden", .title = "Garden", .summary = "Plants.", .order = 1};
static const declare_endpoint mcp_path = {.path = "/mcp", .verbs = 1, .serve = 1};

static const declare_row extremes[EXTREMES] = {
    {.address = {0, 1}, .row_kind = DECLARE_TOOL}, {.address = {UINT16_MAX, UINT16_MAX}, .row_kind = DECLARE_TOOL},
    {.address = {17, 1}, .row_kind = DECLARE_TOOL}, {.address = {1, 6}, .row_kind = DECLARE_TOOL},
    {.address = {1, 1}, .row_kind = 0}, {.address = {1, 1}, .row_kind = 6}, {.address = {1, 1}, .row_kind = UINT8_MAX},
    {.address = {1, 1}, .row_kind = DECLARE_TOOL, .row = DECLARE_ROW_MAX + 1},
    {.address = {1, 1}, .row_kind = DECLARE_FAMILY, .row = UINT16_MAX},
};

static void use_extreme(uint32_t index) {
    uint32_t bytes = record.row.wire_bytes;
    unsigned char hash[DECLARE_HASH_BYTES];
    memcpy(hash, record.row.hash, sizeof hash);
    record.row = extremes[index];
    record.row.wire_bytes = bytes;
    memcpy(record.row.hash, hash, sizeof hash);
}

static bool preset_with(const endpoints_state *state) {
    return evtest_kit_preset(endpoints_bench_kit(), "endpoints.table", state, sizeof *state) == EVTEST_OK;
}

static void t_stored_rows_with_extreme_fields_change_only_ignored(ctest_t *test) {
    CHECK(test, twin_open_front());
    for (uint32_t index = 0; index < EXTREMES; index++) {
        CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
        use_extreme(index);
        CHECK_EQ_I64(test, endpoints_bench_send(BENCH_FOLD, &record), EVTEST_OK);
        CHECK_EQ_U64(test, endpoints_bench_take(BENCH_DELIVER, &record, record.row.wire_bytes, true), EVTEST_OK);
        CHECK_EQ_U64(test, endpoints_bench_outputs(), 0);
    }
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.ignored, EXTREMES);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.generation, 0);
    CHECK_EQ_U64(test, endpoints_bench_state()->texts.used, 0);
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
    CHECK(test, endpoints_bench_answers(&record, ENDPOINTS_ACCEPTED, 1));
}

static void t_ignored_saturates_at_the_top_of_its_type(ctest_t *test) {
    CHECK(test, endpoints_bench_open_front());
    memcpy(&preset, endpoints_bench_state(), sizeof preset);
    preset.menu.ignored = UINT16_MAX;
    CHECK(test, preset_with(&preset));
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
    use_extreme(0);
    CHECK_EQ_I64(test, endpoints_bench_send(BENCH_FOLD, &record), EVTEST_OK);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.ignored, UINT16_MAX);
}

static void t_generation_saturates_at_the_top_of_its_type(ctest_t *test) {
    CHECK(test, endpoints_bench_open_front());
    memcpy(&preset, endpoints_bench_state(), sizeof preset);
    preset.menu.generation = UINT32_MAX;
    CHECK(test, preset_with(&preset));
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
    CHECK(test, endpoints_bench_decides(&record, ENDPOINTS_ACCEPTED, UINT32_MAX));
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.generation, UINT32_MAX);
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.tool_count, 1);
}

static void extreme_state(void) {
    memset(&preset, 0xFF, sizeof preset);
    preset.own = endpoints_bench_front();
    for (uint16_t slot = 0; slot < ENDPOINTS_FAMILIES_MAX; slot++) preset.menu.families[slot].accepted = 0;
    for (uint16_t slot = 0; slot < ENDPOINTS_ROWS_MAX; slot++) preset.rows.endpoints[slot].accepted = 1;
}

static void t_a_state_at_every_extreme_is_read_without_going_outside(ctest_t *test) {
    CHECK(test, endpoints_bench_open_front());
    extreme_state();
    CHECK(test, preset_with(&preset));
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
    CHECK(test, endpoints_bench_decides(&record, ENDPOINTS_FULL, UINT32_MAX));
    CHECK(test, rows_family(&record, 0, &garden));
    CHECK(test, endpoints_bench_decides(&record, ENDPOINTS_FULL, UINT32_MAX));
    CHECK(test, rows_endpoint(&record, 2, &mcp_path));
    CHECK(test, endpoints_bench_decides(&record, ENDPOINTS_ACCEPTED, UINT32_MAX));
    CHECK_EQ_U64(test, endpoints_bench_state()->rows.endpoint_count, ENDPOINTS_ROWS_MAX);
    CHECK_EQ_U64(test, endpoints_bench_state()->rows.endpoints[2].path_bytes, 4);
}

static void t_a_wire_longer_than_its_tail_is_malformed_and_counted(ctest_t *test) {
    endpoints_decision decision;
    endpoints_input input = {.row = &record.row, .tail = record.wire};
    memset(&kept, 0, sizeof kept);
    CHECK(test, rows_tool(&record, rows_address(2, 1), 0, &lamp));
    input.tail_bytes = record.row.wire_bytes - 1;
    CHECK(test, endpoints_decide(&kept, &input, &decision));
    CHECK_EQ_U64(test, decision.verdict, ENDPOINTS_MALFORMED);
    CHECK_EQ_U64(test, decision.answered, 1);
    CHECK_EQ_U64(test, decision.ignored, 1);
    endpoints_apply(&kept, &decision);
    CHECK_EQ_U64(test, kept.menu.ignored, 1);
    input.tail = NULL;
    CHECK(test, endpoints_decide(&kept, &input, &decision));
    CHECK_EQ_U64(test, decision.verdict, ENDPOINTS_MALFORMED);
}

static void t_a_null_argument_decides_and_applies_nothing(ctest_t *test) {
    endpoints_decision decision;
    endpoints_input input = {.row = NULL};
    memset(&kept, 0, sizeof kept);
    CHECK(test, !endpoints_decide(NULL, &input, &decision));
    CHECK(test, !endpoints_decide(&kept, NULL, &decision));
    CHECK(test, !endpoints_decide(&kept, &input, &decision));
    CHECK(test, !endpoints_decide(&kept, &input, NULL));
    endpoints_apply(NULL, &decision);
    endpoints_apply(&kept, NULL);
    CHECK_EQ_U64(test, kept.menu.generation, 0);
}

static void t_a_row_of_a_refused_step_is_accepted_again_unchanged(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, rows_family(&record, 4, &garden));
    CHECK_EQ_I64(test, endpoints_bench_send(BENCH_FOLD, &record), EVTEST_OK);
    memcpy(&kept, endpoints_bench_state(), sizeof kept);
    CHECK_EQ_U64(test, kept.menu.generation, 1);
    CHECK(test, endpoints_bench_decides(&record, ENDPOINTS_ACCEPTED, 1));
    CHECK(test, memcmp(&kept, endpoints_bench_state(), sizeof kept) == 0);
}

CTEST_SUITE("endpoints_stored",
            {"stored_rows_with_extreme_fields_change_only_ignored", t_stored_rows_with_extreme_fields_change_only_ignored},
            {"ignored_saturates_at_the_top_of_its_type", t_ignored_saturates_at_the_top_of_its_type},
            {"generation_saturates_at_the_top_of_its_type", t_generation_saturates_at_the_top_of_its_type},
            {"a_state_at_every_extreme_is_read_without_going_outside", t_a_state_at_every_extreme_is_read_without_going_outside},
            {"a_wire_longer_than_its_tail_is_malformed_and_counted", t_a_wire_longer_than_its_tail_is_malformed_and_counted},
            {"a_null_argument_decides_and_applies_nothing", t_a_null_argument_decides_and_applies_nothing},
            {"a_row_of_a_refused_step_is_accepted_again_unchanged", t_a_row_of_a_refused_step_is_accepted_again_unchanged})
