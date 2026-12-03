#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/declare/tests/declare_bench.h"
#include "lib/mod/endpoints/endpoints.h"

enum { AREA_BYTES = 524288, JOURNAL_BYTES = 8388608, STEP_BYTES = 524288, ROWS = 6, FRONT_SYSTEM = 3 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(declare_scratch)];
static declare_state declarer;
static declare_state declarer_initial;
static endpoints_state table;
static endpoints_state table_initial;
static evtest_kit kit;

static const ev_entry *const entries[] = {&clock_tick_entry, &declare_row_entry, &endpoints_verdict_entry};
static const ev_catalog *const libraries[] = {&clock_library, &declare_library, &endpoints_library};
static const ev_catalog catalog = {.name = "bench.front", .scope = 1, .entries = entries, .entry_count = 3,
                                   .libraries = libraries, .library_count = 3};
static const ev_instance instances[] = {
    {.module = &declare_module, .state = &declarer, .initial = &declarer_initial, .state_bytes = sizeof declarer},
    {.module = &endpoints_module, .state = &table, .initial = &table_initial, .state_bytes = sizeof table},
};
static const ev_subsystem subsystem = {.name = "front", .catalog = &catalog, .instances = instances, .instance_count = 2};
static const ev_kind_ref inputs[] = {{BENCH_TICK, &clock_tick_entry}};

static bool open_with(call_address declaring, call_address serving) {
    evtest_config config = {.system_name = "bench", .subsystem = &subsystem, .module = "declare.rows", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = FRONT_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = 1};
    memset(&declarer_initial, 0, sizeof declarer_initial);
    memset(&table_initial, 0, sizeof table_initial);
    declarer_initial.table = *bench_table(BENCH_FRONT);
    declarer_initial.progress.own = declaring;
    table_initial.own = serving;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static const declare_progress *progress(void) {
    return evtest_state(&kit.bench, "declare.progress", NULL);
}

static uint32_t count_accepted(void) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) count += progress()->rows[place].accepted;
    return count;
}

static void t_the_endpoint_table_accepts_every_row_the_declarer_sends(ctest_t *test) {
    const call_address front = {FRONT_SYSTEM, 1};
    CHECK(test, open_with(front, front));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, count_accepted(), ROWS);
    CHECK_EQ_U64(test, table.menu.tool_count, 2);
    CHECK_EQ_U64(test, table.menu.generation, ROWS);
    CHECK_EQ_U64(test, table.rows.endpoint_count, 1);
}

static void t_an_accepted_table_is_not_declared_again(ctest_t *test) {
    const call_address front = {FRONT_SYSTEM, 1};
    clock_tick tick = {0, 0};
    evtest_event event = {.kind = BENCH_TICK, .len = sizeof tick, .payload = &tick, .time_us = bench_t0, .stored = false};
    CHECK(test, open_with(front, front));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, bench_t0), EVTEST_OK);
    for (uint32_t round = 0; round < 130; round++) {
        event.time_us += BENCH_SECOND;
        CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    }
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_U64(test, table.menu.generation, ROWS);
}

static void t_front_only_rows_are_refused_and_sent_again_after_a_start(ctest_t *test) {
    const call_address other = {2, 1};
    const call_address front = {FRONT_SYSTEM, 1};
    CHECK(test, open_with(other, front));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, count_accepted(), 2);
    CHECK_EQ_U64(test, table.menu.generation, 2);
    CHECK_EQ_U64(test, table.menu.tool_count, 2);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2u * (ROWS - 2u));
    CHECK_EQ_U64(test, count_accepted(), 2);
}

CTEST_SUITE("declare_table",
            {"the_endpoint_table_accepts_every_row_the_declarer_sends", t_the_endpoint_table_accepts_every_row_the_declarer_sends},
            {"an_accepted_table_is_not_declared_again", t_an_accepted_table_is_not_declared_again},
            {"front_only_rows_are_refused_and_sent_again_after_a_start",
             t_front_only_rows_are_refused_and_sent_again_after_a_start})
