#include <string.h>

#include "systems/outside/d1/d1_parse/tests/d1_parse_direct.h"

enum { AREA_BYTES = 8388608, RECORDS_MAX = 16384, WINDOWS_MAX = 2, SYSTEM = 3, HASH_MARK = 0x6B };

typedef struct record {
    uint16_t kind;
    uint32_t length;
    uint32_t offset;
    uint64_t seq;
} record;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char inline_room[sizeof(outcall_answered) + OUTCALL_ANSWERED_TAIL_MAX];
static record records[RECORDS_MAX];
static uint32_t record_count;
static uint32_t area_used;
static d1_parse_state state;
static d1_parse_scratch scratch;
static uint64_t next_seq;
static const ev_handler *calling;
static uint32_t call_kinds[EV_MAX_EMITS];
static uint32_t windows;
static uint32_t most_windows;
static uint32_t ticks;
static uint32_t refuse_at;
static uint32_t reserves;
static bool refused;
static bool pending;
static uint64_t go_seq;
static core_str_t blob_body;
static const unsigned char *handled;
static uint32_t handled_bytes;
static unsigned char blob_hash[OUTCALL_HASH_BYTES];

bool d1_parse_direct_open(void) {
    memset(&state, 0, sizeof state);
    bench_default_brands(&state.brands);
    next_seq = 1;
    go_seq = 0;
    refuse_at = 0;
    blob_body = (core_str_t){NULL, 0};
    direct_forget();
    return true;
}

void direct_forget(void) {
    record_count = 0;
    area_used = 0;
    most_windows = 0;
    ticks = 0;
}

void direct_blob(core_str_t body, const unsigned char hash[OUTCALL_HASH_BYTES]) {
    blob_body = body;
    memcpy(blob_hash, hash, sizeof blob_hash);
}

static void fold_into(const ev_selector *selector, void *into, const ev_head *head, const unsigned char *payload) {
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        if (row->kind == head->kind && head->len >= row->least) row->fold(into, head, payload);
    }
}

static void fold_one(const ev_head *head, const unsigned char *payload) {
    fold_into(&d1_parse_module.selectors[0], &state.walk, head, payload);
    fold_into(&d1_parse_module.selectors[1], &state.brands, head, payload);
}

const d1_parse_brands *direct_brands(void) { return &state.brands; }

uint64_t d1_parse_direct_fold(uint16_t kind, const void *payload, uint32_t length) {
    ev_head head = {.len = length, .kind = kind, .seq = next_seq++};
    fold_one(&head, payload);
    return head.seq;
}

static int emit_slot(uint16_t kind) {
    for (uint16_t index = 0; calling != NULL && index < calling->emit_count; index++) {
        if (calling->emits[index].kind == kind) return index;
    }
    return -1;
}

static unsigned char *fake_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    int slot = emit_slot(kind);
    (void)out;
    reserves++;
    if (refuse_at != 0 && reserves >= refuse_at) refused = true;
    if (refused || pending || slot < 0 || call_kinds[slot] >= calling->emits[slot].most ||
        record_count >= RECORDS_MAX || len > AREA_BYTES - area_used) {
        refused = true;
        return NULL;
    }
    call_kinds[slot]++;
    records[record_count] = (record){.kind = kind, .length = len, .offset = area_used, .seq = 0};
    pending = true;
    return area + area_used;
}

static void fake_commit(ev_out *out) {
    (void)out;
    if (!pending) return;
    pending = false;
    area_used += (records[record_count].length + 7u) & ~7u;
    record_count++;
}

static void *fake_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = d1_parse_module.scratch_bytes;
    return scratch.bytes;
}

static bool named(const unsigned char *hash) {
    for (uint32_t place = 0; place + OUTCALL_HASH_BYTES <= handled_bytes; place++) {
        if (memcmp(handled + place, hash, OUTCALL_HASH_BYTES) == 0) return true;
    }
    return false;
}

static const unsigned char *fake_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    (void)view;
    *bytes = 0;
    if (++windows > WINDOWS_MAX) refused = true;
    if (windows > most_windows) most_windows = windows;
    if (refused || blob_body.ptr == NULL || memcmp(hash, blob_hash, sizeof blob_hash) != 0 || !named(hash)) return NULL;
    *bytes = (uint32_t)blob_body.len;
    return (const unsigned char *)blob_body.ptr;
}

static void fresh_call(void) {
    memset(call_kinds, 0, sizeof call_kinds);
    memset(&scratch, 0, sizeof scratch);
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint16_t index = 0; index < d1_parse_module.handler_count; index++) {
        if (d1_parse_module.handlers[index].kind == kind) return &d1_parse_module.handlers[index];
    }
    return NULL;
}

static void fold_outputs(uint32_t first) {
    for (uint32_t index = first; index < record_count; index++) {
        ev_head head = {.len = records[index].length, .kind = records[index].kind, .seq = next_seq++};
        records[index].seq = head.seq;
        fold_one(&head, area + records[index].offset);
    }
}

static bool handle(const ev_head *head, const unsigned char *payload) {
    ev_view_read reads[2] = {{.state = &state.walk, .bytes = sizeof state.walk},
                             {.state = &state.brands, .bytes = sizeof state.brands}};
    ev_view view = {.reads = reads, .read_count = 2, .blob = fake_blob, .system = SYSTEM};
    ev_out out = {.reserve = fake_reserve, .commit = fake_commit, .scratch = fake_scratch};
    uint32_t first = record_count, used = area_used;
    calling = handler_of(head->kind);
    if (calling == NULL || head->len < calling->least) return false;
    view.tail = payload + calling->least;
    view.tail_bytes = head->len - calling->least;
    handled = payload;
    handled_bytes = head->len;
    fresh_call();
    windows = reserves = 0;
    refused = pending = false;
    calling->handle(&view, head, payload, &out);
    if (!refused && !pending) return true;
    record_count = first;
    area_used = used;
    return false;
}

static bool step_once(uint16_t kind, const void *payload, uint32_t length) {
    ev_head head = {.len = length, .kind = kind, .seq = next_seq++};
    uint32_t first = record_count;
    if (!handle(&head, payload)) return false;
    fold_one(&head, payload);
    fold_outputs(first);
    return true;
}

static bool wake_holds(uint32_t first) {
    clockwake_need need = d1_parse_need(&state.walk, INT64_MIN);
    uint32_t wakes = 0;
    for (uint32_t index = first; index < record_count; index++) wakes += records[index].kind == D1_CLOCK_WAKE ? 1u : 0u;
    if (wakes > 1) return false;
    return need.seconds == 0 || (state.walk.wake_s > 0 && state.walk.wake_s <= need.seconds);
}

bool direct_step(uint16_t kind, const void *payload, uint32_t length) {
    uint32_t first = record_count;
    return step_once(kind, payload, length) && wake_holds(first);
}

static bool cascade(uint32_t first) {
    uint32_t last = record_count;
    for (uint32_t index = first; index < last; index++) {
        ev_head head = {.len = records[index].length, .kind = records[index].kind, .seq = records[index].seq};
        uint32_t after = record_count;
        if (head.kind != D1_PARSE_SLICE) continue;
        if (!handle(&head, area + records[index].offset)) return false;
        fold_outputs(after);
    }
    return true;
}

uint32_t d1_parse_direct_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < record_count; index++) found += records[index].kind == kind ? 1u : 0u;
    return found;
}

uint32_t d1_parse_direct_total(void) { return record_count; }

uint32_t direct_most_windows(void) { return most_windows; }

const unsigned char *direct_at(uint32_t index, uint16_t *kind, uint32_t *length) {
    if (index >= record_count) return NULL;
    *kind = records[index].kind;
    *length = records[index].length;
    return area + records[index].offset;
}

const unsigned char *direct_record(uint16_t kind, uint32_t nth, uint32_t *length, uint64_t *seq) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < record_count; index++) {
        if (records[index].kind != kind || seen++ != nth) continue;
        if (length != NULL) *length = records[index].length;
        if (seq != NULL) *seq = records[index].seq;
        return area + records[index].offset;
    }
    return NULL;
}

bool direct_result(outcall_result *result) {
    uint32_t count = d1_parse_direct_count(D1_OUTCALL_RESULT);
    const unsigned char *bytes = count == 0 ? NULL : direct_record(D1_OUTCALL_RESULT, count - 1, NULL, NULL);
    if (bytes == NULL) return false;
    if (result != NULL) memcpy(result, bytes, sizeof *result);
    return true;
}

const d1_parse_walk *direct_walk(void) { return &state.walk; }

uint64_t d1_parse_direct_go(uint16_t operation, const void *arg) {
    outcall_go request;
    memset(&request, 0, sizeof request);
    request.call = BENCH_CALL;
    request.service = BENCH_SERVICE;
    request.operation = operation;
    request.attempt = 1;
    memcpy(request.arg, arg, sizeof request.arg);
    go_seq = d1_parse_direct_fold(D1_OUTCALL_GO, &request, sizeof request);
    return go_seq;
}

void direct_refuse_at(uint32_t nth) { refuse_at = nth; }

outcall_answered direct_answered_of(void) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = BENCH_HTTP_OK;
    answered.exchanged = 1;
    answered.in_blob = 1;
    memset(answered.blob_hash, HASH_MARK, sizeof answered.blob_hash);
    return answered;
}

bool d1_parse_direct_answered(const outcall_answered *answered, core_str_t body) {
    direct_blob(body, answered->blob_hash);
    return direct_step(D1_OUTCALL_ANSWERED, answered, sizeof *answered);
}

bool direct_answer_inline(uint16_t status, core_str_t body) {
    outcall_answered answered = direct_answered_of();
    if (body.len > OUTCALL_ANSWERED_TAIL_MAX) return false;
    answered.in_blob = 0;
    answered.status = status;
    answered.body_bytes = (uint32_t)body.len;
    memcpy(inline_room, &answered, sizeof answered);
    if (body.len > 0) memcpy(inline_room + sizeof answered, body.ptr, body.len);
    return direct_step(D1_OUTCALL_ANSWERED, inline_room, (uint32_t)(sizeof answered + body.len));
}

bool direct_answer_blob(core_str_t body) {
    outcall_answered answered = direct_answered_of();
    return d1_parse_direct_answered(&answered, body);
}

bool direct_tick(void) {
    clock_tick tick;
    uint32_t first = record_count;
    memset(&tick, 0, sizeof tick);
    ticks++;
    return step_once(D1_CLOCK_TICK, &tick, sizeof tick) && cascade(first) && wake_holds(first);
}

uint32_t direct_ticks(void) { return ticks; }

uint8_t direct_walk_call(uint16_t operation, const void *arg, core_str_t body, void *done) {
    outcall_result result;
    direct_forget();
    if (d1_parse_direct_go(operation, arg) == 0 || !direct_answer_blob(body)) return UINT8_MAX;
    for (uint32_t tick = 0; tick <= D1_PARSE_SLICES_MAX && !direct_result(NULL); tick++) {
        if (!direct_tick()) return UINT8_MAX;
    }
    if (!direct_result(&result)) return UINT8_MAX - 1;
    if (done != NULL) memcpy(done, result.done_arg, sizeof result.done_arg);
    return result.outcome;
}
