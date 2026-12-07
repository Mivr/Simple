#include <string.h>

#include "systems/outside/icash/icash_request/tests/icash_request_direct.h"

enum { READS_ALL = 2 };

static outside_money_state money_state;
static icash_request_state session_state;
static icash_request_scratch scratch;
static _Alignas(8) unsigned char area[DIRECT_OUT_BYTES];
static direct_output outputs[DIRECT_OUTPUTS];
static uint32_t output_count;
static uint32_t area_used;
static uint32_t scratch_given;
static bool pending;
static bool room_refused;

void icash_request_direct_open(void) {
    memset(&money_state, 0, sizeof money_state);
    memset(&session_state, 0, sizeof session_state);
    output_count = 0;
}

icash_request_session *direct_session(void) { return &session_state.session; }

const outside_money_money *icash_request_direct_money(void) { return &money_state.money; }

static void fold_into(const ev_selector *selector, unsigned char *state, const ev_head *head, const void *payload) {
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        if (row->kind == head->kind && head->len >= row->least) row->fold(state + selector->offset, head, payload);
    }
}

static ev_head head_of(uint16_t kind, uint32_t length) {
    ev_head head = {.len = length, .kind = kind, .seq = DIRECT_GO_SEQ, .time_us = (int64_t)BENCH_NOW * 1000000};
    return head;
}

void direct_set_money(const outside_money_money *money) {
    if (money != NULL) memcpy(&money_state.money, money, sizeof money_state.money);
}

void direct_fold_money(uint16_t kind, const void *payload, uint32_t length) {
    ev_head head = head_of(kind, length);
    fold_into(&outside_money_module.selectors[0], (unsigned char *)&money_state, &head, payload);
}

void direct_fold_session(uint16_t kind, const void *payload, uint32_t length) {
    ev_head head = head_of(kind, length);
    fold_into(&icash_request_module.selectors[0], (unsigned char *)&session_state, &head, payload);
}

static const ev_emit *emit_of(uint16_t kind) {
    const ev_handler *handler = &icash_request_module.handlers[0];
    for (uint16_t index = 0; index < handler->emit_count; index++) {
        if (handler->emits[index].kind == kind) return &handler->emits[index];
    }
    return NULL;
}

static uint32_t count_of(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < output_count; index++) count += outputs[index].kind == kind ? 1u : 0u;
    return count;
}

static unsigned char *fake_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    const ev_emit *emit = emit_of(kind);
    (void)out;
    if (room_refused || pending || emit == NULL || count_of(kind) >= emit->most || output_count >= DIRECT_OUTPUTS) return NULL;
    if (len > sizeof area - area_used) return NULL;
    pending = true;
    outputs[output_count] = (direct_output){.kind = kind, .length = len, .payload = area + area_used};
    return area + area_used;
}

static void fake_commit(ev_out *out) {
    (void)out;
    if (!pending) return;
    pending = false;
    area_used += (outputs[output_count].length + 7u) & ~7u;
    output_count++;
}

static void *fake_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    memset(&scratch, 0x5A, sizeof scratch);
    *bytes = scratch_given;
    return scratch.bytes;
}

bool icash_request_direct_go(const outcall_go *outgoing, const direct_setup *setup) {
    ev_view_read reads[READS_ALL] = {{.state = &session_state.session, .bytes = sizeof session_state.session},
                                     {.state = &money_state.money, .bytes = sizeof money_state.money}};
    ev_view view = {.reads = reads, .read_count = setup->reads, .system = BENCH_SYSTEM};
    ev_out out = {.reserve = fake_reserve, .commit = fake_commit, .scratch = fake_scratch};
    ev_head head = {.len = sizeof *outgoing, .kind = ICASH_OUTCALL_GO, .seq = DIRECT_GO_SEQ};
    unsigned char payload[sizeof *outgoing];
    memcpy(payload, outgoing, sizeof payload);
    output_count = 0;
    area_used = 0;
    pending = false;
    room_refused = setup->no_room;
    scratch_given = setup->scratch_bytes;
    icash_request_module.handlers[0].handle(&view, &head, payload, &out);
    return !pending;
}

uint32_t direct_outputs(void) { return output_count; }

direct_output direct_output_at(uint32_t index) {
    direct_output none = {0};
    return index < output_count ? outputs[index] : none;
}

bool icash_request_direct_refused(void) {
    outcall_result result;
    outcall_result want;
    if (output_count != 1 || outputs[0].kind != ICASH_OUTCALL_RESULT || outputs[0].length != sizeof result) return false;
    memcpy(&result, outputs[0].payload, sizeof result);
    memset(&want, 0, sizeof want);
    want.go_seq = DIRECT_GO_SEQ;
    want.outcome = OUTCALL_OUTCOME_REFUSED;
    return memcmp(&result, &want, sizeof want) == 0;
}

bool icash_request_direct_sent(bench_sent *sent) {
    const bench_secrets *secrets = icash_request_bench_default_secrets();
    memset(sent, 0, sizeof *sent);
    if (output_count != 1 || outputs[0].kind != ICASH_OUTCALL_REQUEST || outputs[0].length < sizeof sent->fixed) return false;
    memcpy(&sent->fixed, outputs[0].payload, sizeof sent->fixed);
    if (sent->fixed.go_seq != DIRECT_GO_SEQ) return false;
    if (!icash_request_bench_parts_of(outputs[0].payload + sizeof sent->fixed, outputs[0].length - (uint32_t)sizeof sent->fixed,
                        &sent->fixed, &sent->parts)) {
        return false;
    }
    if (icash_request_bench_fill(sent->parts.path, CRED_PATH_MAX, secrets, &sent->path) != CRED_OK) return false;
    return icash_request_bench_fill(sent->parts.body, CRED_BODY_MAX, secrets, &sent->body) == CRED_OK;
}
