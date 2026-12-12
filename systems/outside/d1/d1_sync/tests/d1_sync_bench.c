#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 4194304, MICROS = 1000000 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_scratch[D1_SYNC_SCRATCH_BYTES];
static d1_sync_state bench_sync_state;
static outside_venue_state bench_venue_state;
static evtest_kit kit;
static bool refusing;
static bool opened;
static int64_t bench_now_s = BENCH_NOW;
static uint64_t bench_starts;
static const ev_entry *bench_foreign_entries[BENCH_FOREIGN_COUNT];

static ev_catalog bench_foreign = {
    .name = "outside.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = bench_foreign_entries,
    .entry_count = BENCH_FOREIGN_COUNT,
};

static void refuser_on_record(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, D1_UNSURE, D1_UNSURE_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = D1_STARTED, .least = sizeof(d1_started), .entry = &d1_started_entry, .handle = refuser_on_record},
    {.kind = D1_ENDED, .least = sizeof(d1_ended), .entry = &d1_ended_entry, .handle = refuser_on_record},
};

static const ev_module refuser_module = {.name = "d1.refuser", .handlers = refuser_handlers,
                                         .handler_count = sizeof refuser_handlers / sizeof refuser_handlers[0]};

static const ev_instance bench_instances[] = {
    {.module = &d1_sync_module, .state = &bench_sync_state, .state_bytes = sizeof bench_sync_state},
    {.module = &refuser_module},
};

static const ev_instance bench_shared[] = {
    {.module = &outside_venue_module, .state = &bench_venue_state, .state_bytes = sizeof bench_venue_state},
};

static const ev_subsystem bench_subsystem = {.name = "d1", .catalog = &d1_catalog, .instances = bench_instances,
                                             .instance_count = 2};

static const ev_kind_ref bench_inputs[] = {
    {D1_CLOCK_TICK, &clock_tick_entry},
    {D1_OUTCALL_DONE, &outcall_done_entry},
    {BENCH_RUN_WANTED, &sync_run_wanted_entry},
    {D1_PULL_AGAIN, &d1_pull_again_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &reservations_requested_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, &reservations_applied_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_FAILED, &reservations_failed_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, &reservations_change_forgotten_entry},
    {OUTSIDE_FOREIGN_RESERVATIONS_SET, &reservations_set_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *now_s = context;
    clockwake_need need = d1_sync_need(&bench_sync_state.sync, &bench_venue_state.venue,
                                       time_known ? *now_s * MICROS : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const uint16_t bench_cross_kinds[] = {
    BENCH_RUN_WANTED, OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, OUTSIDE_FOREIGN_RESERVATIONS_APPLIED,
    OUTSIDE_FOREIGN_RESERVATIONS_FAILED, OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, OUTSIDE_FOREIGN_RESERVATIONS_SET};

static const evtest_need_config bench_need_config = {
    .need = bench_need, .context = &bench_now_s, .wake_selector = "d1.sync",
    .wake_offset = offsetof(d1_sync_sync, wake_s), .tick_kind = D1_CLOCK_TICK, .wake_kind = D1_CLOCK_WAKE,
    .cross_kinds = bench_cross_kinds, .cross_count = sizeof bench_cross_kinds / sizeof bench_cross_kinds[0]};

static bool fill_foreign(void) {
    if (outside_foreign.entry_count + 1u != BENCH_FOREIGN_COUNT) return false;
    memcpy(bench_foreign_entries, outside_foreign.entries, outside_foreign.entry_count * sizeof bench_foreign_entries[0]);
    bench_foreign_entries[BENCH_FOREIGN_COUNT - 1] = &sync_run_wanted_entry;
    return true;
}

static bool bench_open(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &bench_foreign,
                            .shared = bench_shared, .shared_count = 1, .module = "d1.sync", .area = bench_area,
                            .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = &bench_need_config};
    if (!fill_foreign()) return false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool d1_sync_bench_reset(void) {
    refusing = false;
    bench_now_s = BENCH_NOW;
    bench_starts = 0;
    if (!opened) {
        opened = bench_open();
        return opened;
    }
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *d1_sync_bench_kit(void) {
    return &kit;
}

const d1_sync_sync *d1_sync_bench_sync(void) {
    return evtest_state(&kit.bench, "d1.sync", NULL);
}

const outside_venue_venue *bench_venue(void) {
    return evtest_state(&kit.bench, "outside.venue", NULL);
}

bool d1_sync_bench_preset(const d1_sync_sync *image) {
    return evtest_kit_preset(&kit, "d1.sync", image, sizeof *image) == EVTEST_OK;
}

void d1_sync_bench_at(int64_t now_s) {
    bench_now_s = now_s;
}

int64_t d1_sync_bench_now(void) {
    return bench_now_s;
}

void d1_sync_bench_refusing(bool enabled) {
    refusing = enabled;
}

static evtest_event event_of(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = bench_now_s * MICROS,
                          .stored = stored};
    return event;
}

evtest_rc d1_sync_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = event_of(kind, bytes, length, stored);
    return evtest_kit_fold(&kit, &event);
}

evtest_rc d1_sync_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = event_of(kind, bytes, length, stored);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc d1_sync_bench_step(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = event_of(kind, bytes, length, stored);
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_delivery(&kit, &event);
}

evtest_rc d1_sync_bench_kit_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = event_of(kind, bytes, length, false);
    return evtest_kit_step(&kit, &event);
}

evtest_rc d1_sync_bench_start(void) {
    bench_starts++;
    return evtest_kit_start(&kit, bench_starts, bench_now_s * MICROS);
}

uint32_t d1_sync_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t d1_sync_bench_output_kind(uint32_t index) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool d1_sync_bench_output(uint16_t kind, void *into, uint32_t length) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < d1_sync_bench_outputs(); index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind) continue;
        if (head.len != length || payload == NULL) return false;
        memcpy(into, payload, length);
        return true;
    }
    return false;
}

bool d1_sync_bench_kinds(const uint16_t *kinds, uint32_t count) {
    if (d1_sync_bench_outputs() != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (d1_sync_bench_output_kind(index) != kinds[index]) return false;
    }
    return true;
}

uint64_t bench_output_seq(uint16_t kind) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < d1_sync_bench_outputs(); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload) && head.kind == kind) return head.seq;
    }
    return 0;
}
