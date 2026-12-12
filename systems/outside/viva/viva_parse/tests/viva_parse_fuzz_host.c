#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz.h"

typedef struct host_turn {
    ev_out out;
    const ev_handler *row;
    uint32_t pending;
    bool reserved;
} host_turn;

static viva_parse_state host_state;
static viva_parse_scratch host_scratch_room;
static fuzz_output outputs[FUZZ_OUTPUTS];
static uint32_t output_count;
static clock_wake host_wakes[FUZZ_OUTPUTS];
static uint32_t host_wake_count;
static unsigned char blob_hash[VIVA_HASH_BYTES];
static core_str_t blob_body;
static uint32_t blob_reads;
static const unsigned char *handled;
static uint32_t handled_bytes;
static uint64_t host_seq;

void host_reset(void) {
    memset(&host_state, 0, sizeof host_state);
    memset(blob_hash, 0, sizeof blob_hash);
    blob_body = (core_str_t){NULL, 0};
    output_count = 0;
    host_seq = 1;
}

viva_parse_walk *host_walk(void) {
    return &host_state.walk;
}

void host_set_blob(const unsigned char *hash, core_str_t body) {
    memcpy(blob_hash, hash, sizeof blob_hash);
    blob_body = body;
}

uint32_t host_outputs(void) {
    return output_count;
}

const fuzz_output *host_output_at(uint32_t index) {
    return index < output_count ? &outputs[index] : NULL;
}

static uint16_t emit_place(const ev_handler *row, uint16_t kind) {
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
    host_turn *turn = (host_turn *)(void *)out;
    uint16_t place = emit_place(turn->row, kind);
    viva_parse_fuzz_require(!turn->reserved && place != EV_NO_KIND && output_count < FUZZ_OUTPUTS);
    viva_parse_fuzz_require(len <= FUZZ_RECORD_BYTES && emitted_of(kind) < turn->row->emits[place].most);
    memset(&outputs[output_count], 0, sizeof outputs[output_count]);
    outputs[output_count].head.kind = kind;
    outputs[output_count].head.len = len;
    turn->pending = place;
    turn->reserved = true;
    return outputs[output_count].payload;
}

static void host_commit(ev_out *out) {
    host_turn *turn = (host_turn *)(void *)out;
    const ev_entry *entry = turn->row->emits[turn->pending].entry;
    fuzz_output *made = &outputs[output_count];
    viva_parse_fuzz_require(turn->reserved);
    viva_parse_fuzz_require(evcat_layout(entry, made->payload, made->head.len) == EVCAT_VALID);
    viva_parse_fuzz_require(evcat_values(entry, made->payload, made->head.len) == EVCAT_VALID);
    turn->reserved = false;
    output_count++;
}

static void *host_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof host_scratch_room;
    return &host_scratch_room;
}

static bool named(const unsigned char *hash) {
    for (uint32_t offset = 0; offset + VIVA_HASH_BYTES <= handled_bytes; offset++) {
        if (memcmp(handled + offset, hash, VIVA_HASH_BYTES) == 0) return true;
    }
    return false;
}

static const unsigned char *host_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    (void)view;
    *bytes = 0;
    viva_parse_fuzz_require(blob_reads < 1);
    if (!named(hash) || blob_body.ptr == NULL || memcmp(hash, blob_hash, sizeof blob_hash) != 0) return NULL;
    blob_reads++;
    *bytes = (uint32_t)blob_body.len;
    return (const unsigned char *)blob_body.ptr;
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint16_t index = 0; index < viva_parse_module.handler_count; index++) {
        if (viva_parse_module.handlers[index].kind == kind) return &viva_parse_module.handlers[index];
    }
    viva_parse_fuzz_require(false);
    return NULL;
}

static void fold_one(uint16_t kind, const unsigned char *payload, uint32_t len, uint64_t seq) {
    const ev_selector *selector = &viva_parse_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = seq};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&host_state.walk, &head, payload);
    }
}

void host_fold(uint16_t kind, const void *payload, uint32_t len) {
    fold_one(kind, payload, len, host_seq++);
}

static void split_wakes(void) {
    uint32_t kept = 0;
    host_wake_count = 0;
    for (uint32_t index = 0; index < output_count; index++) {
        if (outputs[index].head.kind != VIVA_CLOCK_WAKE) {
            if (kept != index) outputs[kept] = outputs[index];
            kept++;
            continue;
        }
        viva_parse_fuzz_require(outputs[index].head.len == sizeof(clock_wake));
        memcpy(&host_wakes[host_wake_count], outputs[index].payload, sizeof(clock_wake));
        host_wake_count++;
    }
    output_count = kept;
}

static uint64_t handled_seq;

static void handle(const ev_handler *row, const unsigned char *payload, uint32_t length, uint32_t tail_bytes) {
    ev_view_read reads[] = {{.state = &host_state.walk, .bytes = sizeof host_state.walk},
                            {.state = &host_state.config, .bytes = sizeof host_state.config}};
    uint32_t fixed = length - tail_bytes;
    ev_view view = {.reads = reads, .tail = payload + fixed, .blob = host_blob, .read_count = 2,
                    .tail_bytes = tail_bytes, .system = BENCH_SYSTEM};
    host_turn turn = {.out = {.reserve = host_reserve, .commit = host_commit, .scratch = host_scratch}, .row = row};
    ev_head head = {.len = length, .kind = row->kind, .seq = handled_seq};
    viva_parse_fuzz_require(evcat_layout(row->entry, payload, length) == EVCAT_VALID);
    output_count = 0;
    blob_reads = 0;
    handled = payload;
    handled_bytes = fixed;
    memset(&host_scratch_room, 0, sizeof host_scratch_room);
    row->handle(&view, &head, payload, &turn.out);
    viva_parse_fuzz_require(!turn.reserved);
    split_wakes();
}

static void holds_p(void) {
    clockwake_need need = viva_parse_need(&host_state.walk, INT64_MIN);
    viva_parse_fuzz_require(host_wake_count <= 1u);
    viva_parse_fuzz_require(need.seconds == 0 || (host_state.walk.wake_s > 0 && host_state.walk.wake_s <= need.seconds));
}

static void fold_outputs(void) {
    for (uint32_t index = 0; index < output_count; index++) {
        outputs[index].head.seq = host_seq++;
        fold_one(outputs[index].head.kind, outputs[index].payload, outputs[index].head.len, outputs[index].head.seq);
    }
    for (uint32_t index = 0; index < host_wake_count; index++) {
        fold_one(VIVA_CLOCK_WAKE, (const unsigned char *)&host_wakes[index], sizeof host_wakes[index], host_seq);
        host_seq++;
    }
}

static bool slice_follows(void) {
    for (uint32_t index = 0; index < output_count; index++) {
        if (outputs[index].head.kind == VIVA_PARSE_SLICE) return true;
    }
    return false;
}

void host_deliver(uint16_t kind, const unsigned char *payload, uint32_t length, uint32_t tail_bytes) {
    handled_seq = host_seq++;
    handle(handler_of(kind), payload, length, tail_bytes);
    fold_one(kind, payload, length, handled_seq);
    fold_outputs();
    if (!slice_follows()) holds_p();
}

void host_follow(uint32_t index) {
    static fuzz_output record;
    viva_parse_fuzz_require(index < output_count);
    record = outputs[index];
    handled_seq = record.head.seq;
    handle(handler_of(record.head.kind), record.payload, record.head.len, 0);
    fold_outputs();
    holds_p();
}
