#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/money/forecast/forecast.h"

enum { FIXTURE_NIGHT = 20800, FIXTURE_MADE_UTC = 1790000000, FIXTURE_EXPECTED = 123450 };

forecast_t fixture_forecast(int32_t night, int64_t expected_cents, int64_t made_utc);
forecast_t fixture_every_part(int32_t night, int64_t made_utc);
const ev_type_t *fixture_row(uint16_t type);
ev_t fixture_event(uint16_t type, const void *payload, size_t bytes);
ev_t fixture_put(const forecast_t *put);
ev_t fixture_drop(int32_t night);
unsigned fixture_react(const forecast_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap);
unsigned fixture_submit(forecast_slice_t *slice, const ev_t *command, ev_t *out);
forecast_rejected_t fixture_refusal(const ev_t *fact);
uint8_t fixture_reason(const ev_t *fact);
void fixture_fold_set(forecast_slice_t *slice, const forecast_t *record);
void fixture_fill(forecast_slice_t *slice, uint32_t nights, int32_t first_night);

enum { QUEUE_CAP = 64, LOG_CAP = 256, INDEX_WORDS = 1024, RUNTIME_SLICE = 0 };

typedef struct {
    rx_t rx;
    forecast_slice_t slice;
    rx_slice_t memory;
    ev_t queue[QUEUE_CAP];
    ev_t log[LOG_CAP];
    uint64_t index[INDEX_WORDS];
} runtime_t;

static const uint8_t g_reads[1] = {RUNTIME_SLICE};
static rx_fold_desc_t g_folds[1];
static rx_reactor_desc_t g_reactors[1];
static rx_wiring_t g_wiring;
static runtime_t g_live, g_replayed;
static rx_effects_t g_effects;

static bool module_uses_only_its_slice(const club_module_t *module) {
    return module->n_folds == 1 && module->n_reactors == 1 && module->folds[0].slice == FORECAST_SLICE &&
           module->reactors[0].n_reads == 1 && module->reactors[0].reads[0] == FORECAST_SLICE;
}

static bool wire_from_module(const club_module_t *module) {
    const club_fold_t *fold = &module->folds[0];
    const club_reactor_t *reactor = &module->reactors[0];
    if (!module_uses_only_its_slice(module)) return false;
    g_folds[0] = (rx_fold_desc_t){RUNTIME_SLICE, fold->in, fold->n_in, fold->fn, fold->name};
    g_reactors[0] = (rx_reactor_desc_t){reactor->in,    reactor->n_in,     g_reads,       reactor->n_reads,
                                        reactor->emits, reactor->n_emits,  reactor->max_emit, reactor->rank,
                                        reactor->fn,    reactor->name};
    g_wiring = (rx_wiring_t){module->types, module->n_types, g_folds, 1, g_reactors, 1, 1};
    return rxwire_index_bytes(&g_wiring) <= sizeof g_live.index;
}

static bool start(runtime_t *runtime) {
    rx_config_t config;
    if (!wire_from_module(&forecast_module)) return false;
    memset(runtime, 0, sizeof *runtime);
    runtime->memory = (rx_slice_t){&runtime->slice, sizeof runtime->slice};
    config = (rx_config_t){&g_wiring,       &runtime->memory, 1,    runtime->queue, QUEUE_CAP, runtime->log, LOG_CAP,
                           runtime->index,  sizeof runtime->index, NULL, 0,          RX_VERSIONS_BY_CALL};
    return rx_init(&runtime->rx, &config);
}

static bool push_put(const forecast_t *put) {
    ev_t command = fixture_put(put);
    return rx_push(&g_live.rx, &command);
}

static unsigned step_all(uint16_t *types, unsigned cap) {
    unsigned effects = 0;
    while (rx_step(&g_live.rx, &g_effects)) {
        if (g_effects.flags != 0) return 1000;
        if (g_effects.n == 1 && effects < cap) types[effects] = g_effects.ev[0].h.type;
        effects += g_effects.n;
    }
    return effects;
}

static void t_wiring_from_the_module_validates(ctest_t *t) {
    rxwire_report_t report;
    CHECK(t, wire_from_module(&forecast_module));
    CHECK_EQ_U64(t, rxwire_validate(&g_wiring, &report), RXW_OK);
}

static void t_put_through_rx_logs_the_set_fact(ctest_t *t) {
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    uint16_t types[4] = {0};
    CHECK(t, start(&g_live));
    CHECK(t, push_put(&put));
    CHECK_EQ_U64(t, step_all(types, 4), 1);
    CHECK_EQ_U64(t, types[0], FORECAST_SET);
    CHECK_EQ_U64(t, g_effects.ev[0].h.seq, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 1);
    CHECK_EQ_MEM(t, forecast_night(&g_live.slice, FIXTURE_NIGHT), sizeof put, &put, sizeof put);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, RUNTIME_SLICE), 1);
}

static void t_identical_put_through_rx_appends_nothing(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    uint16_t types[4];
    CHECK(t, start(&g_live));
    CHECK(t, push_put(&put));
    CHECK_EQ_U64(t, step_all(types, 4), 1);
    CHECK(t, push_put(&put));
    CHECK_EQ_U64(t, step_all(types, 4), 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 1);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, RUNTIME_SLICE), 1);
}

static void t_refusal_through_rx_is_logged_and_counted(ctest_t *t) {
    forecast_t later = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC + 60);
    forecast_t earlier = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED + 1, FIXTURE_MADE_UTC);
    uint16_t types[4] = {0};
    CHECK(t, start(&g_live));
    CHECK(t, push_put(&later));
    CHECK(t, push_put(&earlier));
    CHECK_EQ_U64(t, step_all(types, 4), 2);
    CHECK_EQ_U64(t, types[1], FORECAST_REJECTED);
    CHECK_EQ_U64(t, fixture_reason(&g_effects.ev[0]), FORECAST_REJECT_OLDER);
    CHECK_EQ_U64(t, g_live.slice.n_rejected, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 2);
}

static void run_a_mixed_history(void) {
    forecast_t first = fixture_forecast(FIXTURE_NIGHT, 40000, FIXTURE_MADE_UTC);
    forecast_t second = fixture_every_part(FIXTURE_NIGHT + 4, FIXTURE_MADE_UTC);
    forecast_t refused = fixture_forecast(FORECAST_NIGHT_MIN - 1, 40000, FIXTURE_MADE_UTC);
    forecast_t replacing = fixture_forecast(FIXTURE_NIGHT, 42000, FIXTURE_MADE_UTC + 5);
    ev_t drop = fixture_drop(FIXTURE_NIGHT + 4);
    uint16_t types[8];
    (void)push_put(&first);
    (void)push_put(&second);
    (void)push_put(&refused);
    (void)push_put(&replacing);
    (void)rx_push(&g_live.rx, &drop);
    (void)step_all(types, 8);
}

static unsigned replay_into_a_fresh_runtime(void) {
    elog_it_t it;
    const ev_t *e;
    unsigned replayed = 0;
    if (!start(&g_replayed)) return 0;
    if (!elog_since(rx_log(&g_live.rx), elog_oldest(rx_log(&g_live.rx)), &it)) return 0;
    while ((e = elog_next(&it)) != NULL) {
        if (!rx_push(&g_replayed.rx, e) || !rx_step(&g_replayed.rx, &g_effects) || g_effects.n != 0) return 0;
        replayed++;
    }
    return replayed;
}

static void t_replaying_the_log_rebuilds_the_same_slice(ctest_t *t) {
    CHECK(t, start(&g_live));
    run_a_mixed_history();
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 5);
    CHECK_EQ_U64(t, g_live.slice.n_nights, 1);
    CHECK_EQ_U64(t, g_live.slice.n_rejected, 1);
    CHECK_EQ_U64(t, replay_into_a_fresh_runtime(), 5);
    CHECK_EQ_MEM(t, &g_replayed.slice, sizeof g_replayed.slice, &g_live.slice, sizeof g_live.slice);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_replayed.rx)), 5);
}

CTEST_SUITE("forecast_rx",
    {"wiring_from_the_module_validates", t_wiring_from_the_module_validates},
    {"put_through_rx_logs_the_set_fact", t_put_through_rx_logs_the_set_fact},
    {"identical_put_through_rx_appends_nothing", t_identical_put_through_rx_appends_nothing},
    {"refusal_through_rx_is_logged_and_counted", t_refusal_through_rx_is_logged_and_counted},
    {"replaying_the_log_rebuilds_the_same_slice", t_replaying_the_log_rebuilds_the_same_slice})
