#include <string.h>

#include "systems/outside/d1/d1_request/tests/d1_request_direct.h"

static outside_venue_state venue_state;
static d1_request_scratch scratch;
static _Alignas(8) unsigned char area[DIRECT_OUT_BYTES];
static uint32_t output_count;
static uint32_t output_bytes;
static uint16_t output_kind;
static uint32_t scratch_given;
static bool pending;
static bool room_refused;

void d1_request_direct_open(void) {
    memset(&venue_state, 0, sizeof venue_state);
    output_count = 0;
}

const outside_venue_venue *direct_venue(void) { return &venue_state.venue; }

void d1_request_direct_fold(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    const ev_selector *selector = &outside_venue_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        if (row->kind == kind && length >= row->least) row->fold((unsigned char *)&venue_state + selector->offset, &head, payload);
    }
}

static bool allowed(uint16_t kind) {
    const ev_handler *handler = &d1_request_module.handlers[0];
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

bool d1_request_direct_go(const outcall_go *outgoing, const direct_setup *setup) {
    ev_view_read reads[1] = {{.state = &venue_state.venue, .bytes = sizeof venue_state.venue}};
    ev_view view = {.reads = reads, .read_count = setup->no_venue ? 0u : 1u, .system = BENCH_SYSTEM};
    ev_out out = {.reserve = fake_reserve, .commit = fake_commit, .scratch = fake_scratch};
    ev_head head = {.len = sizeof *outgoing, .kind = D1_OUTCALL_GO, .seq = DIRECT_GO_SEQ};
    unsigned char payload[sizeof *outgoing];
    memcpy(payload, outgoing, sizeof payload);
    output_count = 0;
    pending = false;
    room_refused = setup->no_room;
    scratch_given = setup->scratch_bytes;
    d1_request_module.handlers[0].handle(&view, &head, payload, &out);
    return !pending;
}

uint32_t d1_request_direct_outputs(void) { return output_count; }

const unsigned char *d1_request_direct_output(uint16_t *kind, uint32_t *length) {
    if (output_count == 0) return NULL;
    *kind = output_kind;
    *length = output_bytes;
    return area;
}

bool direct_refused(void) {
    outcall_result result;
    outcall_result want;
    if (output_count != 1 || output_kind != D1_OUTCALL_RESULT || output_bytes != sizeof result) return false;
    memcpy(&result, area, sizeof result);
    memset(&want, 0, sizeof want);
    want.go_seq = DIRECT_GO_SEQ;
    want.outcome = OUTCALL_OUTCOME_REFUSED;
    return memcmp(&result, &want, sizeof want) == 0;
}

bool d1_request_direct_sent(bench_sent *sent) {
    memset(sent, 0, sizeof *sent);
    if (output_count != 1 || output_kind != D1_OUTCALL_REQUEST || output_bytes < sizeof sent->fixed) return false;
    memcpy(&sent->fixed, area, sizeof sent->fixed);
    if (sent->fixed.go_seq != DIRECT_GO_SEQ) return false;
    if (!d1_request_bench_parts_of(area + sizeof sent->fixed, output_bytes - (uint32_t)sizeof sent->fixed, &sent->fixed, &sent->parts)) {
        return false;
    }
    return d1_request_bench_fill_sent(sent);
}

bool direct_request(reservations_requested *fixed, const core_str_t texts[BENCH_TEXT_FIELDS], int64_t time_us) {
    static _Alignas(8) unsigned char room[sizeof(reservations_requested) + BENCH_TEXT_FIELDS * UINT16_MAX];
    uint16_t *lengths[BENCH_TEXT_FIELDS] = {&fixed->name_bytes, &fixed->phone_bytes, &fixed->email_bytes,
                                             &fixed->notes_bytes, &fixed->reason_bytes};
    uint32_t length = sizeof *fixed;
    for (size_t field = 0; field < BENCH_TEXT_FIELDS; field++) {
        size_t len = texts == NULL || texts[field].len > UINT16_MAX ? 0 : texts[field].len;
        *lengths[field] = (uint16_t)len;
        if (len > 0) memcpy(room + length, texts[field].ptr, len);
        if (len > 0) fixed->texts |= (uint8_t)(1u << field);
        length += (uint32_t)len;
    }
    memcpy(room, fixed, sizeof *fixed);
    d1_request_direct_fold(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, room, length, time_us);
    return outside_venue_entry_of(&venue_state.venue, fixed->change) != NULL;
}

void direct_mirror(const char *uuid, uint8_t status) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    d1_request_fx_id(uuid, core.reservation);
    d1_request_fx_id(fx_event_a, core.event);
    core.status = status;
    core.party = 2;
    d1_request_direct_fold(OUTSIDE_FOREIGN_RESERVATIONS_SET, &core, sizeof core, 0);
}

outcall_go direct_change_go(uint16_t operation, uint32_t change) {
    outside_venue_outbound outbound;
    d1_arg_change arg;
    memset(&arg, 0, sizeof arg);
    if (outside_venue_outbound_of(&venue_state.venue, change, &outbound)) (void)d1_request_change_arg(&outbound, 0, &arg);
    return d1_request_bench_go_of(operation, &arg);
}
