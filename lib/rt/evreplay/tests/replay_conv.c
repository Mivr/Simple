#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_host.h"

enum { CONV_EVENT_PAYLOAD_AT = 48, CONV_RECEIVED_PAYLOAD_AT = 64, CONV_TIME_START = 5000000 };

static bool quiet_visit(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static bool seq_visit(void *context, const rawfile_record *record) {
    (void)context;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->system == 0 || record->system > EV_MAX_SYSTEMS) return false;
    host.conv_seq[record->system - 1u] = record->head.seq + 1u;
    return true;
}

bool conv_reopen(void) {
    rawfile_open_args args = host_file_args(false);
    rawfile_opened opened;
    uint16_t system;
    for (system = 0; system < EV_MAX_SYSTEMS; system++) host.conv_seq[system] = 1;
    host.used = 0;
    args.visit = seq_visit;
    if (rawfile_open(&host.file, &args, &opened) != RAWFILE_OK) return false;
    memset(host_area, 0, sizeof host_area);
    return true;
}

bool conv_create(void) {
    rawfile_open_args args = host_file_args(true);
    rawfile_opened opened;
    uint16_t system;
    memset(&host, 0, sizeof host);
    for (system = 0; system < EV_MAX_SYSTEMS; system++) host.conv_seq[system] = 1;
    args.visit = quiet_visit;
    if (rawfile_open(&host.file, &args, &opened) != RAWFILE_OK) return false;
    memset(host_area, 0, sizeof host_area);
    return true;
}

uint64_t conv_offset(void) {
    return rawfile_synced_end(&host.file) + host.used;
}

uint64_t conv_seq(uint16_t system) {
    return system < EV_MAX_SYSTEMS ? host.conv_seq[system] : 0;
}

static bool put(const rawfile_event *event, ev_bytes payload) {
    uint32_t place = event->origin == NULL ? CONV_EVENT_PAYLOAD_AT : CONV_RECEIVED_PAYLOAD_AT;
    uint32_t size = rawfile_put_event(host_area + host.used, KIT_GROUP_BYTES - host.used, event);
    if (size == 0) return false;
    if (payload.len > 0) memcpy(host_area + host.used + place, payload.bytes, payload.len);
    if (!rawfile_seal(host_area + host.used, size)) return false;
    host.used += size;
    host.conv_seq[event->system - 1u]++;
    return true;
}

static rawfile_event event_of(uint16_t system, uint16_t kind, uint64_t cause, uint32_t len) {
    rawfile_event event;
    memset(&event, 0, sizeof event);
    event.system = (uint16_t)(system + 1u);
    event.head.len = len;
    event.head.kind = kind;
    event.head.seq = host.conv_seq[system];
    event.head.cause = cause;
    event.head.time_us = CONV_TIME_START - (int64_t)event.head.seq * 777;
    return event;
}

bool conv_event(uint16_t system, uint16_t kind, uint64_t cause, ev_bytes payload) {
    rawfile_event event;
    if (system >= EV_MAX_SYSTEMS) return false;
    event = event_of(system, kind, cause, payload.len);
    return put(&event, payload);
}

bool conv_received(uint16_t system, uint16_t kind, const rawfile_origin *origin, ev_bytes payload) {
    rawfile_event event;
    if (system >= EV_MAX_SYSTEMS) return false;
    event = event_of(system, kind, 0, payload.len);
    event.origin = origin;
    return put(&event, payload);
}

bool conv_body(rawfile_type type, const unsigned char *bytes, uint32_t count) {
    ev_bytes data = {bytes, count, 0};
    uint32_t size = rawfile_put_body(host_area + host.used, KIT_GROUP_BYTES - host.used, type, data);
    host.used += size;
    return size > 0;
}

bool conv_commit(void) {
    bool committed = host_commit_bytes(host.used);
    if (host.used > 0) memset(host_area, 0, host.used + RAWFILE_COMMIT_BYTES);
    host.used = 0;
    return committed;
}

bool conv_end_import(uint16_t systems) {
    unsigned char bytes[8 + 8 * EV_MAX_SYSTEMS];
    uint16_t system;
    uint32_t index;
    memset(bytes, 0, sizeof bytes);
    bytes[0] = (unsigned char)systems;
    bytes[2] = 2;
    for (system = 0; system < systems && system < EV_MAX_SYSTEMS; system++) {
        uint64_t last = host.conv_seq[system] - 1u;
        for (index = 0; index < 8; index++) bytes[8u + 8u * system + index] = (unsigned char)(last >> (8u * index));
    }
    if (!conv_commit()) return false;
    if (!conv_body(RAWFILE_IMPORT, bytes, 8u + 8u * systems)) return false;
    return conv_commit();
}

void conv_close(void) {
    rawfile_close(&host.file);
}
