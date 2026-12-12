#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_fuzz.h"

enum { HOST_OUTPUTS = 8, HOST_BYTES = 128, HOST_WORLDS = 3, HOUR = 3600, DAY = 86400 };

typedef struct host_output {
    ev_head head;
    _Alignas(8) unsigned char payload[HOST_BYTES];
} host_output;

typedef struct host_turn {
    ev_out out;
    const ev_handler *row;
    uint32_t pending;
    bool reserved;
} host_turn;

static outside_money_money worlds_money[HOST_WORLDS];
static outside_venue_venue worlds_venue[HOST_WORLDS];
static host_output outputs[HOST_OUTPUTS];
static viva_sync_world reads;
static uint32_t output_count;
static clock_wake wakes[HOST_OUTPUTS];
static uint32_t wake_count;
static uint32_t world;
static bool worlds_built;

static void need(bool holds) {
    if (!holds) abort();
}

static bool seed_world(void) {
    bool all = bench_mark(BENCH_NOON - 2 * DAY);
    all = viva_sync_bench_sale(1, BENCH_EVENING - HOUR) && all;
    all = viva_sync_bench_wallet(BENCH_WALLET, 1) && all;
    all = viva_sync_bench_txn(1, BENCH_NOON) && all;
    return bench_cal_event(1, BENCH_EVENING, BENCH_EVENING + 6 * HOUR, BENCH_CAL_PUBLISHED) && all;
}

static void build_worlds(void) {
    need(viva_sync_bench_reset());
    worlds_money[0] = *viva_sync_bench_money();
    worlds_venue[0] = *viva_sync_bench_venue();
    need(seed_world());
    worlds_money[1] = *viva_sync_bench_money();
    worlds_venue[1] = *viva_sync_bench_venue();
    need(bench_mark(BENCH_EVENING - HOUR));
    worlds_money[2] = *viva_sync_bench_money();
    worlds_venue[2] = *viva_sync_bench_venue();
    worlds_built = true;
}

void fuzz_host_world(uint8_t choice) {
    if (!worlds_built) build_worlds();
    world = choice % HOST_WORLDS;
}

const viva_sync_world *fuzz_host_reads(int64_t now_utc) {
    reads.money = &worlds_money[world];
    reads.venue = &worlds_venue[world];
    reads.now_utc = now_utc;
    return &reads;
}

static uint16_t emitted(const ev_handler *row, uint16_t kind) {
    for (uint16_t index = 0; index < row->emit_count; index++) {
        if (row->emits[index].kind == kind) return index;
    }
    return EV_NO_KIND;
}

static uint32_t emitted_of(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < output_count; index++) count += outputs[index].head.kind == kind ? 1u : 0u;
    return count;
}

static unsigned char *host_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    host_turn *turn = (host_turn *)out;
    uint16_t place = emitted(turn->row, kind);
    need(!turn->reserved && place != EV_NO_KIND && output_count < HOST_OUTPUTS && len <= HOST_BYTES);
    need(emitted_of(kind) < turn->row->emits[place].most);
    memset(&outputs[output_count], 0, sizeof outputs[output_count]);
    outputs[output_count].head.kind = kind;
    outputs[output_count].head.len = len;
    turn->pending = place;
    turn->reserved = true;
    return outputs[output_count].payload;
}

static void host_commit(ev_out *out) {
    host_turn *turn = (host_turn *)out;
    const ev_entry *entry = turn->row->emits[turn->pending].entry;
    host_output *made = &outputs[output_count];
    need(turn->reserved);
    need(evcat_layout(entry, made->payload, made->head.len) == EVCAT_VALID);
    need(evcat_values(entry, made->payload, made->head.len) == EVCAT_VALID);
    turn->reserved = false;
    output_count++;
}

static _Alignas(16) unsigned char host_room[VIVA_SYNC_SCRATCH_BYTES];

static void *host_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof host_room;
    return host_room;
}

static void number_outputs(const fuzz_record *record) {
    for (uint32_t index = 0; index < output_count; index++) {
        outputs[index].head.seq = record->seq + 1u + index;
        outputs[index].head.cause = record->seq;
        outputs[index].head.time_us = record->time_us;
    }
}

static void split_wakes(void) {
    uint32_t kept = 0;
    wake_count = 0;
    for (uint32_t index = 0; index < output_count; index++) {
        if (outputs[index].head.kind != VIVA_CLOCK_WAKE) {
            if (kept != index) outputs[kept] = outputs[index];
            kept++;
            continue;
        }
        need(outputs[index].head.len == sizeof(clock_wake));
        memcpy(&wakes[wake_count], outputs[index].payload, sizeof(clock_wake));
        wake_count++;
    }
    output_count = kept;
}

uint32_t fuzz_wakes(clock_wake *first) {
    if (wake_count > 0) *first = wakes[0];
    return wake_count;
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint16_t index = 0; index < viva_sync_module.handler_count; index++) {
        if (viva_sync_module.handlers[index].kind == kind) return &viva_sync_module.handlers[index];
    }
    return NULL;
}

static bool accepted(const ev_handler *row, const fuzz_record *record, bool stored) {
    if (evcat_layout(row->entry, record->payload, record->length) != EVCAT_VALID) return false;
    return stored || evcat_values(row->entry, record->payload, record->length) == EVCAT_VALID;
}

bool fuzz_host_deliver(const viva_sync_sync *sync, uint16_t kind, const fuzz_record *record, bool stored) {
    static const uint16_t slots[] = {BENCH_RUN_WANTED};
    const ev_handler *row = handler_of(kind);
    ev_view_read views[] = {{.state = sync, .bytes = sizeof *sync},
                            {.state = &worlds_money[world], .bytes = sizeof worlds_money[world]},
                            {.state = &worlds_venue[world], .bytes = sizeof worlds_venue[world]}};
    ev_view view = {.reads = views, .slots = slots, .read_count = 3, .slot_count = 1, .system = BENCH_SYSTEM};
    host_turn turn = {.out = {.reserve = host_reserve, .commit = host_commit, .scratch = host_scratch}, .row = row};
    ev_head head = {.len = record->length, .kind = kind, .seq = record->seq, .time_us = record->time_us};
    output_count = 0;
    wake_count = 0;
    need(row != NULL);
    if (!accepted(row, record, stored)) return false;
    row->handle(&view, &head, record->payload, &turn.out);
    need(!turn.reserved);
    split_wakes();
    number_outputs(record);
    return true;
}

uint32_t fuzz_outputs(void) {
    return output_count;
}

uint16_t fuzz_output_kind(uint32_t index) {
    return index < output_count ? outputs[index].head.kind : (uint16_t)EV_NO_KIND;
}

bool viva_sync_fuzz_output_at(uint32_t index, ev_head *head, const unsigned char **payload) {
    if (index >= output_count) return false;
    *head = outputs[index].head;
    *payload = outputs[index].payload;
    return true;
}

bool fuzz_output(uint16_t kind, void *into, uint32_t length) {
    for (uint32_t index = 0; index < output_count; index++) {
        if (outputs[index].head.kind != kind) continue;
        if (outputs[index].head.len < length) return false;
        memcpy(into, outputs[index].payload, length);
        return true;
    }
    return false;
}

bool fuzz_kinds(const uint16_t *kinds, uint32_t count) {
    if (output_count != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (outputs[index].head.kind != kinds[index]) return false;
    }
    return true;
}
