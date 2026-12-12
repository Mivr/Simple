#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_fuzz.h"

typedef struct host_turn {
    ev_out out;
    const ev_handler *row;
    uint32_t pending;
    bool reserved;
} host_turn;

static fuzz_output outputs[FUZZ_OUTPUTS];
static uint32_t output_count;
static fuzz_output wake_made;
static uint32_t wake_count;
static icash_parse_receipts_scratch scratch;
static unsigned char body_hash[ICASH_HASH_BYTES];
static const unsigned char *body_bytes;
static uint32_t body_length;
static uint32_t blob_reads;
static const unsigned char *handled_payload;
static uint32_t handled_length;

void fuzz_abort_unless(bool holds) {
    if (!holds) abort();
}

void fuzz_set_body(const unsigned char *hash, const unsigned char *body, uint32_t length) {
    memcpy(body_hash, hash, sizeof body_hash);
    body_bytes = body;
    body_length = length;
}

static uint16_t emitted(const ev_handler *row, uint16_t kind) {
    for (uint16_t index = 0; index < row->emit_count; index++) {
        if (row->emits[index].kind == kind) return index;
    }
    return EV_NO_KIND;
}

static uint32_t emitted_of(uint16_t kind) {
    uint32_t count = 0;
    if (kind == ICASH_CLOCK_WAKE) return wake_count;
    for (uint32_t index = 0; index < output_count; index++) count += outputs[index].head.kind == kind ? 1u : 0u;
    return count;
}

static unsigned char *host_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    host_turn *turn = (host_turn *)out;
    uint16_t place = emitted(turn->row, kind);
    fuzz_output *made = kind == ICASH_CLOCK_WAKE ? &wake_made : &outputs[output_count];
    fuzz_abort_unless(!turn->reserved && place != EV_NO_KIND && output_count < FUZZ_OUTPUTS);
    fuzz_abort_unless(len <= FUZZ_RECORD_BYTES && emitted_of(kind) < turn->row->emits[place].most);
    memset(made, 0, sizeof *made);
    made->head.kind = kind;
    made->head.len = len;
    turn->pending = place;
    turn->reserved = true;
    return made->payload;
}

static void host_commit(ev_out *out) {
    host_turn *turn = (host_turn *)out;
    const ev_emit *row = &turn->row->emits[turn->pending];
    bool waking = row->kind == ICASH_CLOCK_WAKE;
    fuzz_output *made = waking ? &wake_made : &outputs[output_count];
    fuzz_abort_unless(turn->reserved);
    fuzz_abort_unless(evcat_layout(row->entry, made->payload, made->head.len) == EVCAT_VALID);
    fuzz_abort_unless(evcat_values(row->entry, made->payload, made->head.len) == EVCAT_VALID);
    turn->reserved = false;
    if (waking) wake_count++;
    else output_count++;
}

static void *host_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof scratch;
    return &scratch;
}

static bool named(const unsigned char *hash) {
    for (uint32_t offset = 0; offset + ICASH_HASH_BYTES <= handled_length; offset++) {
        if (memcmp(handled_payload + offset, hash, ICASH_HASH_BYTES) == 0) return true;
    }
    return false;
}

static const unsigned char *host_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    (void)view;
    *bytes = 0;
    fuzz_abort_unless(blob_reads < 1);
    if (!named(hash) || body_bytes == NULL || memcmp(hash, body_hash, sizeof body_hash) != 0) return NULL;
    blob_reads++;
    *bytes = body_length;
    return body_bytes;
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint16_t index = 0; index < icash_parse_receipts_module.handler_count; index++) {
        if (icash_parse_receipts_module.handlers[index].kind == kind) return &icash_parse_receipts_module.handlers[index];
    }
    return NULL;
}

static bool accepted(const ev_handler *row, const fuzz_record *record, bool stored) {
    if (evcat_layout(row->entry, record->payload, record->length) != EVCAT_VALID) return false;
    return stored || evcat_values(row->entry, record->payload, record->length) == EVCAT_VALID;
}

static void stamp(const fuzz_record *record) {
    for (uint32_t index = 0; index < output_count; index++) {
        outputs[index].head.seq = record->seq + 1u + index;
        outputs[index].head.cause = record->seq;
        outputs[index].head.time_us = record->time_us;
    }
    wake_made.head.seq = record->seq + 1u + output_count;
    wake_made.head.cause = record->seq;
    wake_made.head.time_us = record->time_us;
}

static void fresh_turn(void) {
    output_count = 0;
    wake_count = 0;
    blob_reads = 0;
    memset(&scratch, 0, sizeof scratch);
}

bool receipts_fuzz_host_deliver(const fuzz_states *states, uint16_t kind, const fuzz_record *record, bool stored) {
    const ev_handler *row = handler_of(kind);
    ev_view_read reads[] = {{.state = states->receipts, .bytes = sizeof *states->receipts},
                            {.state = states->tills, .bytes = sizeof *states->tills}};
    uint32_t fixed = record->length - record->tail_bytes;
    ev_view view = {.reads = reads, .tail = record->payload + fixed, .blob = host_blob, .read_count = 2,
                    .tail_bytes = record->tail_bytes, .system = BENCH_SYSTEM};
    host_turn turn = {.out = {.reserve = host_reserve, .commit = host_commit, .scratch = host_scratch}, .row = row};
    ev_head head = {.len = record->length, .kind = kind, .seq = record->seq, .time_us = record->time_us};
    fresh_turn();
    fuzz_abort_unless(row != NULL);
    if (!accepted(row, record, stored)) return false;
    handled_payload = record->payload;
    handled_length = fixed;
    row->handle(&view, &head, record->payload, &turn.out);
    fuzz_abort_unless(!turn.reserved);
    stamp(record);
    return true;
}

uint32_t receipts_fuzz_outputs(void) {
    return output_count;
}

const fuzz_output *fuzz_output_at(uint32_t index) {
    return index < output_count ? &outputs[index] : NULL;
}

const fuzz_output *receipts_fuzz_wake(void) {
    return wake_count > 0 ? &wake_made : NULL;
}
