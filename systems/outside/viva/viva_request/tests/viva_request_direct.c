#include <string.h>

#include "systems/outside/viva/viva_request/tests/viva_request_direct.h"

static viva_parse_config config_read;
static viva_request_scratch scratch;
static _Alignas(8) unsigned char area[DIRECT_OUT_BYTES];
static uint32_t output_count;
static uint32_t output_bytes;
static uint16_t output_kind;
static uint32_t scratch_given;
static bool pending;
static bool room_refused;

direct_setup direct_default(void) {
    direct_setup setup;
    memset(&setup, 0, sizeof setup);
    setup.scratch_bytes = sizeof scratch;
    return setup;
}

void direct_set_config(const viva_parse_config *config) { config_read = *config; }

static bool allowed(uint16_t kind) {
    const ev_handler *handler = &viva_request_module.handlers[0];
    for (uint16_t index = 0; index < handler->emit_count; index++) {
        if (handler->emits[index].kind == kind) return true;
    }
    return false;
}

static unsigned char *fake_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    if (room_refused || pending || output_count > 0 || !allowed(kind) || len > sizeof area) return NULL;
    pending = true;
    output_kind = kind;
    output_bytes = len;
    memset(area, 0xA5, sizeof area);
    return area;
}

static void fake_commit(ev_out *out) {
    (void)out;
    if (!pending) return;
    pending = false;
    output_count++;
}

static void *fake_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    memset(&scratch, 0x5A, sizeof scratch);
    *bytes = scratch_given;
    return scratch.bytes;
}

bool direct_go(const outcall_go *outgoing, const direct_setup *setup) {
    ev_view_read reads[1] = {{.state = &config_read, .bytes = sizeof config_read}};
    ev_view view = {.reads = reads, .read_count = setup->no_config ? 0u : 1u, .system = BENCH_SYSTEM};
    ev_out out = {.reserve = fake_reserve, .commit = fake_commit, .scratch = fake_scratch};
    ev_head head = {.len = sizeof *outgoing, .kind = VIVA_OUTCALL_GO, .seq = DIRECT_GO_SEQ, .time_us = setup->time_us};
    unsigned char payload[sizeof *outgoing];
    memcpy(payload, outgoing, sizeof payload);
    output_count = 0;
    pending = false;
    room_refused = setup->no_room;
    scratch_given = setup->scratch_bytes;
    viva_request_module.handlers[0].handle(&view, &head, payload, &out);
    return !pending;
}

uint32_t viva_request_direct_outputs(void) { return output_count; }

const unsigned char *viva_request_direct_output(uint16_t *kind, uint32_t *length) {
    if (output_count == 0) return NULL;
    *kind = output_kind;
    *length = output_bytes;
    return area;
}

bool viva_request_direct_refused(void) {
    outcall_result result;
    outcall_result want;
    if (output_count != 1 || output_kind != VIVA_OUTCALL_RESULT || output_bytes != sizeof result) return false;
    memcpy(&result, area, sizeof result);
    memset(&want, 0, sizeof want);
    want.go_seq = DIRECT_GO_SEQ;
    want.outcome = OUTCALL_OUTCOME_REFUSED;
    return memcmp(&result, &want, sizeof want) == 0;
}

bool direct_sent(bench_sent *sent) {
    memset(sent, 0, sizeof *sent);
    if (output_count != 1 || output_kind != VIVA_OUTCALL_REQUEST || output_bytes < sizeof sent->fixed) return false;
    memcpy(&sent->fixed, area, sizeof sent->fixed);
    if (sent->fixed.go_seq != DIRECT_GO_SEQ) return false;
    if (!bench_parts_of(area + sizeof sent->fixed, output_bytes - (uint32_t)sizeof sent->fixed, &sent->fixed,
                        &sent->parts)) {
        return false;
    }
    return bench_fill_sent(sent);
}
