#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/tests/link_kit.h"

static _Alignas(8) unsigned char g_area[KIT_AREA_BYTES];

void kit_group_begin(kit_host *host) {
    host->used = 0;
    host->pending_events = 0;
}

uint32_t kit_event_len(uint64_t seq) {
    return 16u + (uint32_t)(seq % 9u);
}

int64_t kit_event_time(uint16_t system, uint64_t seq) {
    return 9000000 - (int64_t)(seq * 1000u) - (int64_t)system;
}

void evlink_kit_payload(uint16_t system, uint64_t seq, unsigned char *payload, uint32_t len) {
    uint32_t index;
    for (index = 0; index < len; index++) payload[index] = (unsigned char)((system * 31u + seq * 7u + index) & 0xFFu);
}

static bool put_record(kit_host *host, const rawfile_event *event, const unsigned char *payload) {
    uint32_t room = KIT_AREA_BYTES - RAWFILE_COMMIT_BYTES - host->used;
    uint32_t size = rawfile_put_event(g_area + host->used, room, event);
    uint32_t payload_at = event->origin == NULL ? 48u : 64u;
    if (size == 0) return false;
    if (event->head.len > 0) memcpy(g_area + host->used + payload_at, payload, event->head.len);
    if (!rawfile_seal(g_area + host->used, size)) return false;
    host->used += size;
    return true;
}

static void log_event(kit_host *host, const rawfile_event *event, uint64_t offset) {
    uint32_t index = host->event_count + host->pending_events;
    if (index >= KIT_MAX_EVENTS) return;
    host->events[index] = (kit_event){event->system, event->head.kind, event->head.len, event->head.seq, offset};
    host->pending_events++;
}

static bool put_event(kit_host *host, uint16_t system, uint16_t kind, const unsigned char *payload) {
    rawfile_event event;
    uint64_t offset = rawfile_synced_end(&host->file) + host->used;
    memset(&event, 0, sizeof event);
    event.system = (uint16_t)(system + 1u);
    event.head.len = kind == EV_KIND_STEP_REFUSED ? KIT_REFUSAL_BYTES : kit_event_len(host->next_seq[system]);
    event.head.kind = kind;
    event.head.seq = host->next_seq[system];
    event.head.time_us = kit_event_time(system, event.head.seq);
    if (!put_record(host, &event, payload)) return false;
    log_event(host, &event, offset);
    host->next_seq[system]++;
    return true;
}

bool kit_group_event(kit_host *host, uint16_t system, uint16_t kind) {
    unsigned char payload[KIT_PAYLOAD_MAX];
    if (system >= EV_MAX_SYSTEMS) return false;
    evlink_kit_payload(system, host->next_seq[system], payload, kit_event_len(host->next_seq[system]));
    return put_event(host, system, kind, payload);
}

bool kit_group_refusal(kit_host *host, uint16_t system, uint16_t origin_number) {
    unsigned char payload[KIT_REFUSAL_BYTES];
    if (system >= EV_MAX_SYSTEMS) return false;
    memset(payload, 0, sizeof payload);
    payload[0] = 1;
    payload[8] = 1;
    payload[16] = 1;
    payload[24] = (unsigned char)(origin_number & 0xFFu);
    payload[25] = (unsigned char)(origin_number >> 8);
    return put_event(host, system, EV_KIND_STEP_REFUSED, payload);
}

bool kit_group_received(kit_host *host, const kit_received *received) {
    rawfile_event event;
    uint16_t target = received->target;
    if (target >= EV_MAX_SYSTEMS || received->len > KIT_PAYLOAD_MAX) return false;
    memset(&event, 0, sizeof event);
    event.system = (uint16_t)(target + 1u);
    event.origin = &received->origin;
    event.head.len = received->len;
    event.head.kind = received->kind;
    event.head.seq = host->next_seq[target];
    event.head.time_us = received->time_us;
    if (!put_record(host, &event, received->payload)) return false;
    host->next_seq[target]++;
    return true;
}

bool kit_group_body(kit_host *host, rawfile_type type, const unsigned char *body, uint32_t bytes) {
    uint32_t room = KIT_AREA_BYTES - RAWFILE_COMMIT_BYTES - host->used;
    ev_bytes data = {body, bytes, 0};
    uint32_t size = rawfile_put_body(g_area + host->used, room, type, data);
    host->used += size;
    return size > 0;
}

rawfile_rc kit_group_commit(kit_host *host) {
    rawfile_rc result;
    if (host->used == 0) return RAWFILE_OK;
    result = rawfile_commit(&host->file, g_area, host->used, KIT_AREA_BYTES);
    if (result == RAWFILE_OK) host->event_count += host->pending_events;
    kit_group_begin(host);
    return result;
}

rawfile_rc kit_emit(kit_host *host, uint16_t system, uint16_t kind, uint32_t count) {
    uint32_t index;
    kit_group_begin(host);
    for (index = 0; index < count; index++) {
        if (!kit_group_event(host, system, kind)) return RAWFILE_ARG;
    }
    return kit_group_commit(host);
}

rawfile_rc kit_refuse(kit_host *host, uint16_t system, uint16_t origin_number) {
    kit_group_begin(host);
    if (!kit_group_refusal(host, system, origin_number)) return RAWFILE_ARG;
    return kit_group_commit(host);
}

static bool group_delivery(kit_host *host, const evlink_delivery *delivery) {
    const rawfile_record *record = &delivery->record;
    kit_received received;
    if (record->head.len > KIT_PAYLOAD_MAX) return false;
    memset(&received, 0, sizeof received);
    received.target = delivery->target;
    received.kind = delivery->kind;
    received.origin = (rawfile_origin){record->system, record->head.seq, record->offset, 0};
    received.len = record->head.len;
    received.time_us = record->head.time_us;
    if (record->head.len > 0) memcpy(received.payload, record->payload, record->head.len);
    return kit_group_received(host, &received);
}

rawfile_rc kit_deliver(kit_host *host, uint16_t target, uint32_t most) {
    evlink_delivery delivery;
    uint32_t count = 0;
    kit_group_begin(host);
    while (count < most) {
        evlink_rc result = evlink_peek(&host->links, target, &delivery);
        if (result == EVLINK_END) break;
        if (result != EVLINK_OK) return result == EVLINK_CORRUPT ? RAWFILE_CORRUPT : RAWFILE_IO;
        if (!group_delivery(host, &delivery)) return RAWFILE_ARG;
        evlink_take(&host->links, target);
        count++;
    }
    host->delivered = count;
    return kit_group_commit(host);
}

rawfile_rc evlink_kit_drain(kit_host *host) {
    uint16_t systems = evplan_system_count(host->links.args.plan);
    uint32_t moved = 1;
    while (moved > 0) {
        uint16_t target;
        moved = 0;
        for (target = 0; target < systems; target++) {
            rawfile_rc result = kit_deliver(host, target, 4);
            if (result != RAWFILE_OK) return result;
            moved += host->delivered;
        }
    }
    return RAWFILE_OK;
}

static bool run_step(kit_host *host, const evplan *plan, const kit_step *step) {
    if (step->operation == KIT_OPEN) return evlink_kit_open(host, plan) == EVLINK_OK;
    if (step->operation == KIT_EMIT) return kit_emit(host, step->system, step->kind, step->count) == RAWFILE_OK;
    if (step->operation == KIT_DELIVER) return kit_deliver(host, step->system, step->count) == RAWFILE_OK;
    if (step->operation == KIT_REFUSE) return kit_refuse(host, step->system, (uint16_t)step->count) == RAWFILE_OK;
    return evlink_kit_drain(host) == RAWFILE_OK;
}

bool evlink_kit_run(kit_host *host, const evplan *plan, const kit_step *steps, uint32_t count) {
    uint32_t index;
    for (index = 0; index < count; index++) {
        if (!run_step(host, plan, &steps[index])) return false;
    }
    return true;
}

kit_received kit_received_of(const kit_host *host, uint32_t event, uint16_t target, uint16_t kind) {
    kit_received received;
    const kit_event *origin = &host->events[event < KIT_MAX_EVENTS ? event : 0];
    uint16_t system = (uint16_t)(origin->system - 1u);
    memset(&received, 0, sizeof received);
    received.target = target;
    received.kind = kind;
    received.origin = (rawfile_origin){origin->system, origin->seq, origin->offset, 0};
    received.len = origin->len;
    received.time_us = kit_event_time(system, origin->seq);
    evlink_kit_payload(system, origin->seq, received.payload, origin->len);
    return received;
}
