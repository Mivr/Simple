#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/front/tests/front_model.h"

enum {
    TYPE_OPENED = 0x0B40,
    TYPE_DONE = 0x0B41,
    TYPE_NOTE_SET = 0x0B42,
    TYPE_REJECTED = 0x0B43,
    KIND_OPENED = 8193,
    KIND_REFUSED = 8195,
    KIND_DONE = 8196,
    NOTE_MAX = 160,
    POOL = 131072,
    CAP = 2048,
    MICROS = 1000000
};

typedef struct model_state {
    uint32_t count;
    bool fault;
    const char *field;
    bool held;
    uint32_t last_corr;
    bool started;
    uint32_t pool;
    unsigned char done[24];
    char note[NOTE_MAX];
    uint32_t note_have;
    uint32_t parts_next;
    uint32_t parts_total;
    model_event events[MODEL_EVENTS];
} model_state;

static model_state state;

static const uint16_t KINDS[12] = {0x0601, 0x0602, 0x0603, 0x0C01, 0x0C02, 0x0D01, 0x0E01, 0x1001, 0x1002, 0x1003, 0x1004, 0x1005};

static uint64_t load(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < count; index++) value |= (uint64_t)bytes[index] << (8u * index);
    return value;
}

static void store(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

static bool all_zero(const unsigned char *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool continuation(const unsigned char *bytes, uint32_t length, uint32_t low, uint32_t high) {
    if (length < 2) return true;
    if (bytes[1] < low || bytes[1] > high) return false;
    for (uint32_t index = 2; index < length; index++) {
        if (bytes[index] < 0x80 || bytes[index] > 0xBF) return false;
    }
    return true;
}

static uint32_t lead_length(uint32_t lead) {
    if (lead < 0x80) return 1;
    if (lead >= 0xC2 && lead <= 0xDF) return 2;
    if (lead >= 0xE0 && lead <= 0xEF) return 3;
    return lead >= 0xF0 && lead <= 0xF4 ? 4 : 0;
}

static uint32_t second_low(uint32_t lead) {
    if (lead == 0xE0) return 0xA0;
    return lead == 0xF0 ? 0x90 : 0x80;
}

static uint32_t second_high(uint32_t lead) {
    if (lead == 0xED) return 0x9F;
    return lead == 0xF4 ? 0x8F : 0xBF;
}

static uint32_t sequence_of(const unsigned char *bytes, uint32_t left) {
    uint32_t length = lead_length(bytes[0]);
    if (length == 0 || length > left) return 0;
    return continuation(bytes, length, second_low(bytes[0]), second_high(bytes[0])) ? length : 0;
}

static bool well_formed(const unsigned char *bytes, uint32_t count, bool plain) {
    uint32_t place = 0;
    while (place < count) {
        uint32_t length;
        if (plain && (bytes[place] < 0x20 || bytes[place] == 0x7F)) return false;
        length = sequence_of(bytes + place, count - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

static bool kind_listed(uint32_t kind) {
    for (uint32_t index = 0; index < 12; index++) {
        if (KINDS[index] == kind) return true;
    }
    return false;
}

static void fail(const char *field) {
    if (!state.fault) state.field = field;
    state.fault = true;
}

static model_event *next_event(uint16_t kind, uint32_t bytes) {
    model_event *event;
    if (state.count >= MODEL_EVENTS) {
        fail("");
        return NULL;
    }
    event = &state.events[state.count++];
    memset(event, 0, sizeof *event);
    event->kind = kind;
    event->bytes = bytes;
    return event;
}

static bool when_fits(int64_t when) {
    return when >= INT64_MIN / MICROS && when <= INT64_MAX / MICROS;
}

static const char *opened_fault(const unsigned char *payload, uint32_t length) {
    if (load(payload + 70, 2) != 0) return "reserved";
    if (!kind_listed((uint32_t)load(payload + 68, 2))) return "kind";
    if (length == 0 || !all_zero(payload + 32 + length, 32 - length)) return "title";
    if (!well_formed(payload + 32, length, true)) return "title";
    if (all_zero(payload + 16, 16)) return "subject";
    if (!when_fits((int64_t)load(payload, 8))) return "time";
    return (int32_t)load(payload + 64, 4) < 0 ? "range" : NULL;
}

static void opened(const unsigned char *payload) {
    uint32_t length = 0;
    const char *problem;
    model_event *event;
    while (length < 32 && payload[32 + length] != 0) length++;
    problem = opened_fault(payload, length);
    if (problem != NULL) fail(problem);
    if (state.fault) return;
    event = next_event(KIND_OPENED, 32 + length);
    if (event == NULL) return;
    store(event->payload, load(payload + 68, 2), 2);
    store(event->payload + 2, length, 2);
    store(event->payload + 4, load(payload + 64, 4), 4);
    store(event->payload + 8, load(payload + 8, 8), 8);
    memcpy(event->payload + 16, payload + 16, 16);
    memcpy(event->payload + 32, payload + 32, length);
    event->timed = true;
    event->when = (int64_t)load(payload, 8);
}

static const char *done_emit_fault(const unsigned char *done) {
    uint32_t notification = (uint32_t)load(done, 4);
    if (!when_fits((int64_t)load(done + 8, 8))) return "time";
    if (notification == 0 || notification > CAP || load(done + 4, 4) == 0) return "range";
    return NULL;
}

static void emit_done(const unsigned char *done, const char *note, uint32_t length) {
    const char *problem = done_emit_fault(done);
    model_event *event;
    if (problem != NULL) fail(problem);
    if (state.fault) return;
    event = next_event(KIND_DONE, 16 + length);
    if (event == NULL) return;
    store(event->payload, load(done, 4), 4);
    store(event->payload + 4, load(done + 4, 4), 4);
    store(event->payload + 8, length, 2);
    if (length > 0) memcpy(event->payload + 16, note, length);
    event->timed = true;
    event->when = (int64_t)load(done + 8, 8);
    state.pool += length;
    state.held = false;
}

static const char *done_fault(const unsigned char *payload, uint32_t length) {
    if (!all_zero(payload + 18, 6)) return "reserved";
    if (length > NOTE_MAX) return "note_bytes";
    return state.pool + length > POOL ? "note_pool_bytes" : NULL;
}

static void done(const unsigned char *payload) {
    uint32_t length = (uint32_t)load(payload + 16, 2);
    const char *problem = done_fault(payload, length);
    if (problem != NULL) fail(problem);
    if (state.fault) return;
    if (length == 0) {
        emit_done(payload, NULL, 0);
        return;
    }
    memcpy(state.done, payload, sizeof state.done);
    memset(state.note, 0, sizeof state.note);
    state.note_have = 0;
    state.parts_next = 0;
    state.parts_total = 0;
    state.held = true;
}

static bool part_valid(const unsigned char *part) {
    uint32_t len = part[19];
    if (part[18] == 0 || part[17] >= part[18] || len == 0 || len > 52) return false;
    if (!all_zero(part + 20 + len, 52 - len)) return false;
    return well_formed(part + 20, len, false);
}

static bool order_fits(const unsigned char *part) {
    if (part[17] == 0) return true;
    return part[17] == state.parts_next && part[18] == state.parts_total;
}

static bool length_fits(const unsigned char *part) {
    uint32_t want = (uint32_t)load(state.done + 16, 2);
    uint32_t start = part[17] == 0 ? 0 : state.note_have;
    if (start + part[19] > want) return false;
    return part[17] + 1u != part[18] || start + part[19] == want;
}

static bool part_fits(const unsigned char *part) {
    if (!part_valid(part) || part[16] != 1 || load(part, 4) != load(state.done, 4)) return false;
    return all_zero(part + 4, 12) && order_fits(part) && length_fits(part);
}

static void note_part(const unsigned char *payload) {
    if (!state.held) fail("note_without_done");
    if (state.fault) return;
    if (!part_fits(payload)) fail("note_part");
    if (state.fault) return;
    memcpy(state.note + (payload[17] == 0 ? 0 : state.note_have), payload + 20, payload[19]);
    state.note_have = (payload[17] == 0 ? 0 : state.note_have) + payload[19];
    state.parts_next = payload[17] + 1u;
    state.parts_total = payload[18];
    if (state.parts_next == state.parts_total) emit_done(state.done, state.note, state.note_have);
}

static void rejected(const unsigned char *payload) {
    uint32_t command = (uint32_t)load(payload + 4, 2);
    model_event *event;
    if (command != 0x0B00 && command != 0x0B01) fail("command");
    if (payload[7] != 0) fail("reserved");
    if (payload[6] == 0 || payload[6] > 8) fail("range");
    if (state.fault) return;
    event = next_event(KIND_REFUSED, 8);
    if (event == NULL) return;
    store(event->payload, load(payload, 4), 4);
    event->payload[4] = command == 0x0B00 ? 1 : 2;
    event->payload[5] = payload[6];
}

static uint32_t size_of_type(uint16_t type) {
    if (type == TYPE_OPENED || type == TYPE_NOTE_SET) return 72;
    if (type == TYPE_DONE) return 24;
    return type == TYPE_REJECTED ? 8 : 0;
}

void convert_front_model_reset(void) {
    memset(&state, 0, sizeof state);
    state.field = "";
}

void model_preset_pool(uint32_t pool) {
    state.pool = pool;
}

static void boundary(uint32_t corr) {
    if (state.started && corr != state.last_corr && state.held) fail("note_incomplete");
    state.started = true;
    state.last_corr = corr;
}

void model_call(uint32_t corr) {
    if (!state.fault) boundary(corr);
}

static const char *feed_fault(uint16_t type, uint8_t version, const unsigned char *payload) {
    uint32_t size = size_of_type(type);
    if (size == 0 || version != 1) return "unmapped";
    if (!all_zero(payload + size, MODEL_PAYLOAD_IN - size)) return "";
    return state.held && type != TYPE_NOTE_SET ? "note_incomplete" : NULL;
}

void model_feed(uint16_t type, uint8_t version, uint32_t corr, const unsigned char *payload) {
    const char *problem;
    if (state.fault) return;
    boundary(corr);
    if (state.fault) return;
    problem = feed_fault(type, version, payload);
    if (problem != NULL) fail(problem);
    if (state.fault) return;
    if (type == TYPE_OPENED) opened(payload);
    if (type == TYPE_DONE) done(payload);
    if (type == TYPE_NOTE_SET) note_part(payload);
    if (type == TYPE_REJECTED) rejected(payload);
}

void model_finish(void) {
    if (state.held) fail("note_incomplete");
}

bool model_faulty(void) {
    return state.fault;
}

const char *model_field(void) {
    return state.field;
}

uint32_t convert_front_model_count(void) {
    return state.count;
}

const model_event *model_event_at(uint32_t index) {
    return index < state.count ? &state.events[index] : NULL;
}
