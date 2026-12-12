#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 4194304, MICROS = 1000000 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_scratch[VIVA_SYNC_SCRATCH_BYTES];
static viva_sync_state bench_sync_state;
static outside_money_state bench_money_state;
static outside_venue_state bench_venue_state;
static viva_sync_sync bench_image;
static evtest_kit kit;
static bool refusing;
static bool opened;
static int64_t bench_now_s = BENCH_EVENING;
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
    if (refusing) (void)ev_reserve(out, VIVA_UNSURE, VIVA_UNSURE_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = VIVA_STARTED, .least = sizeof(viva_started), .entry = &viva_started_entry, .handle = refuser_on_record},
    {.kind = VIVA_ENDED, .least = sizeof(viva_ended), .entry = &viva_ended_entry, .handle = refuser_on_record},
};

static const ev_module refuser_module = {.name = "viva.refuser", .handlers = refuser_handlers,
                                         .handler_count = sizeof refuser_handlers / sizeof refuser_handlers[0]};

static const ev_instance bench_instances[] = {
    {.module = &viva_sync_module, .state = &bench_sync_state, .state_bytes = sizeof bench_sync_state},
    {.module = &refuser_module},
};

static const ev_instance bench_shared[] = {
    {.module = &outside_money_module, .state = &bench_money_state, .state_bytes = sizeof bench_money_state},
    {.module = &outside_venue_module, .state = &bench_venue_state, .state_bytes = sizeof bench_venue_state},
};

static const ev_subsystem bench_subsystem = {.name = "viva", .catalog = &viva_catalog,
                                             .instances = bench_instances, .instance_count = 2};

static const ev_kind_ref bench_inputs[] = {
    {VIVA_CLOCK_TICK, &clock_tick_entry},
    {VIVA_OUTCALL_DONE, &outcall_done_entry},
    {VIVA_PULL_AGAIN, &viva_pull_again_entry},
    {BENCH_RUN_WANTED, &sync_run_wanted_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *now_s = context;
    clockwake_need need = viva_sync_need(&bench_sync_state.sync, &bench_money_state.money, &bench_venue_state.venue,
                                         time_known ? *now_s * MICROS : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const uint16_t bench_cross_kinds[] = {BENCH_RUN_WANTED, OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET,
                                             OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, OUTSIDE_FOREIGN_CALENDAR_EVENT_SET,
                                             OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED};

static const evtest_need_config bench_need_config = {
    .need = bench_need, .context = &bench_now_s, .wake_selector = "viva.sync",
    .wake_offset = offsetof(viva_sync_sync, wake_s), .tick_kind = VIVA_CLOCK_TICK, .wake_kind = VIVA_CLOCK_WAKE,
    .cross_kinds = bench_cross_kinds, .cross_count = sizeof bench_cross_kinds / sizeof bench_cross_kinds[0]};

static bool fill_foreign(void) {
    if (outside_foreign.entry_count + 1u != BENCH_FOREIGN_COUNT) return false;
    memcpy(bench_foreign_entries, outside_foreign.entries, outside_foreign.entry_count * sizeof bench_foreign_entries[0]);
    bench_foreign_entries[BENCH_FOREIGN_COUNT - 1] = &sync_run_wanted_entry;
    return true;
}

static bool bench_open(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &bench_foreign,
                            .shared = bench_shared, .shared_count = 2, .module = "viva.sync", .area = bench_area,
                            .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = &bench_need_config};
    if (!fill_foreign()) return false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool viva_sync_bench_account_keys(uint8_t keys) {
    viva_account_set account = {.keys = keys};
    return viva_sync_bench_fold(VIVA_ACCOUNT_SET, &account, sizeof account, true) == EVTEST_OK;
}

static bool reopened(void) {
    if (!opened) {
        opened = bench_open();
        return opened;
    }
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

bool viva_sync_bench_reset(void) {
    refusing = false;
    bench_now_s = BENCH_EVENING;
    bench_starts = 0;
    return reopened() && viva_sync_bench_account_keys(1);
}

evtest_kit *viva_sync_bench_kit(void) {
    return &kit;
}

const viva_sync_sync *viva_sync_bench_sync(void) {
    return evtest_state(&kit.bench, "viva.sync", NULL);
}

const outside_money_money *viva_sync_bench_money(void) {
    return evtest_state(&kit.bench, "outside.money", NULL);
}

const outside_venue_venue *viva_sync_bench_venue(void) {
    return evtest_state(&kit.bench, "outside.venue", NULL);
}

bool viva_sync_bench_preset(const viva_sync_sync *image) {
    return evtest_kit_preset(&kit, "viva.sync", image, sizeof *image) == EVTEST_OK;
}

bool bench_edit(void (*change)(viva_sync_sync *image)) {
    bench_image = *viva_sync_bench_sync();
    change(&bench_image);
    return viva_sync_bench_preset(&bench_image);
}

void viva_sync_bench_at(int64_t now_s) {
    bench_now_s = now_s;
}

int64_t bench_now(void) {
    return bench_now_s;
}

void viva_sync_bench_refusing(bool enabled) {
    refusing = enabled;
}

static evtest_event event_of(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = bench_now_s * MICROS,
                          .stored = stored};
    return event;
}

evtest_rc viva_sync_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = event_of(kind, bytes, length, stored);
    return evtest_kit_fold(&kit, &event);
}

evtest_rc viva_sync_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = event_of(kind, bytes, length, stored);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc viva_sync_bench_step(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = event_of(kind, bytes, length, stored);
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_delivery(&kit, &event);
}

evtest_rc bench_kit_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = event_of(kind, bytes, length, false);
    return evtest_kit_step(&kit, &event);
}

evtest_rc viva_sync_bench_start(void) {
    bench_starts++;
    return evtest_kit_start(&kit, bench_starts, bench_now_s * MICROS);
}

uint32_t viva_sync_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t bench_output_kind(uint32_t index) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

uint64_t viva_sync_bench_output_seq(uint16_t kind) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < viva_sync_bench_outputs(); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload) && head.kind == kind) return head.seq;
    }
    return 0;
}

bool viva_sync_bench_output(uint16_t kind, void *into, uint32_t length) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < viva_sync_bench_outputs(); index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind) continue;
        if (head.len < length || payload == NULL) return false;
        memcpy(into, payload, length);
        return true;
    }
    return false;
}

bool viva_sync_bench_kinds(const uint16_t *kinds, uint32_t count) {
    if (viva_sync_bench_outputs() != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (bench_output_kind(index) != kinds[index]) return false;
    }
    return true;
}
