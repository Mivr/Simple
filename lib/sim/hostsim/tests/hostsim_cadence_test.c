#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_disk.h"
#include "apps/club/clubd/clubd_root.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/hostsim.h"

enum { WALL_START = 1790000000, CASE_SECONDS = 10, TRACE_TICKS = 32 };

static const int64_t MICROS = 1000000;

typedef struct tick_trace {
    uint32_t count;
    int64_t stamps[TRACE_TICKS];
    clock_tick ticks[TRACE_TICKS];
} tick_trace;

typedef struct cadence_seen {
    const drvclock *clock_driver;
    tick_trace traces[DRVCLOCK_BINDINGS];
} cadence_seen;

static hostsim cadence_sim;
static cadence_seen seen;
static root_config dense_root;

static bool in_window(int64_t time_us) {
    int64_t from = (int64_t)WALL_START * MICROS;
    return time_us >= from && time_us < from + (int64_t)CASE_SECONDS * MICROS;
}

static uint16_t row_of(const cadence_seen *view, const rawfile_record *record) {
    for (uint16_t index = 0; index < view->clock_driver->config.binding_count; index++) {
        const drvclock_binding *binding = &view->clock_driver->bindings[index];
        if (record->system == binding->system + 1u && record->head.kind == binding->tick_kind) return index;
    }
    return DRVCLOCK_NO_BINDING;
}

static bool keep_tick(void *context, const rawfile_record *record) {
    cadence_seen *view = context;
    uint16_t row;
    tick_trace *trace;
    if (record->type != RAWFILE_EVENT || record->payload == NULL || record->head.len != sizeof(clock_tick)) return true;
    row = row_of(view, record);
    if (row == DRVCLOCK_NO_BINDING || !in_window(record->head.time_us)) return true;
    trace = &view->traces[row];
    if (trace->count >= TRACE_TICKS) return false;
    trace->stamps[trace->count] = record->head.time_us;
    memcpy(&trace->ticks[trace->count], record->payload, sizeof(clock_tick));
    trace->count++;
    return true;
}

static bool run_ten_seconds(void) {
    hostsim_config given = {.root = &dense_root};
    dense_root = clubd_root_config;
    dense_root.clock_mode = DRVCLOCK_DENSE;
    if (!club_disk_ready(&given)) return false;
    if (!hostsim_init(&cadence_sim, &given) || hostsim_serve_keys(&cadence_sim) != 1) return false;
    if (hostsim_start(&cadence_sim) != HOSTSIM_RUNNING || hostsim_quiesce(&cadence_sim) != HOSTSIM_RUNNING) return false;
    if (hostsim_now(&cadence_sim) % DRVCLOCK_SECOND_MS != 0) return false;
    hostsim_wall_set(&cadence_sim, WALL_START);
    if (hostsim_run_for(&cadence_sim, (uint64_t)CASE_SECONDS * DRVCLOCK_SECOND_MS) != HOSTSIM_RUNNING) return false;
    if (hostsim_stop(&cadence_sim) != ROOT_EXIT_OK) return false;
    memset(&seen, 0, sizeof seen);
    seen.clock_driver = &cadence_sim.memory.clock;
    return hostsim_records(&cadence_sim, keep_tick, &seen) == RAWFILE_OK;
}

static void check_trace(ctest_t *test, const tick_trace *trace) {
    CHECK_EQ_U64(test, trace->count, CASE_SECONDS);
    for (uint32_t index = 0; index < trace->count && index < CASE_SECONDS; index++) {
        CHECK_EQ_I64(test, trace->stamps[index], ((int64_t)WALL_START + (int64_t)index) * MICROS);
        CHECK_EQ_U64(test, trace->ticks[index].missed, 0);
        CHECK_EQ_U64(test, trace->ticks[index].at_s, trace->ticks[0].at_s + index);
        CHECK_EQ_U64(test, trace->ticks[index].asked_s, 0);
    }
}

static void t_every_clock_binding_ticks_once_a_second_from_a_whole_second(ctest_t *test) {
    CHECK(test, run_ten_seconds());
    CHECK_EQ_U64(test, cadence_sim.memory.clock.config.binding_count, 15);
    CHECK_EQ_U64(test, cadence_sim.memory.clock.config.mode, DRVCLOCK_DENSE);
    for (uint16_t index = 0; index < cadence_sim.memory.clock.config.binding_count; index++) {
        check_trace(test, &seen.traces[index]);
    }
}

CTEST_SUITE("hostsim_cadence",
            {"every_clock_binding_ticks_once_a_second_from_a_whole_second",
             t_every_clock_binding_ticks_once_a_second_from_a_whole_second})
