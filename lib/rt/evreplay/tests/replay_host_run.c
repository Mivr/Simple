#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_host.h"

typedef enum host_source { SOURCE_NONE = 0, SOURCE_INBOX, SOURCE_LINK } host_source;

typedef struct host_copy {
    unsigned char bytes[KIT_PAYLOAD_MAX];
    rawfile_origin origin;
} host_copy;

bool host_push(const kit_ask *ask) {
    if (host.inbox_count >= KIT_INBOX || ask->note_bytes > NOTE_MAX) return false;
    host.inbox[host.inbox_count] = *ask;
    host.inbox_count++;
    return true;
}

static uint32_t ask_payload(const kit_ask *ask, unsigned char *payload) {
    desk_ask fixed = {ask->key, ask->amount, ask->mode, ask->note_bytes};
    memcpy(payload, &fixed, sizeof fixed);
    memcpy(payload + sizeof fixed, ask->note, ask->note_bytes);
    return (uint32_t)sizeof fixed + ask->note_bytes;
}

static bool same_group_delivery(void);

static bool take_inbox(void) {
    unsigned char payload[KIT_PAYLOAD_MAX];
    evstep_input input = {FRONT, false, NULL, {0, DESK_ASK, 0, 0, 0, 0}, payload};
    kit_ask ask = host.inbox[0];
    memmove(host.inbox, host.inbox + 1, (host.inbox_count - 1u) * sizeof host.inbox[0]);
    host.inbox_count--;
    input.head.len = ask_payload(&ask, payload);
    input.head.seq = host.next_seq[FRONT];
    input.head.time_us = host_clock();
    host.inbox_next[FRONT] = false;
    if (!host_step(&input)) return false;
    if (host.setup.fault == FAULT_SAME_GROUP && !host.setup.fault_fired) return same_group_delivery();
    return true;
}

static bool fault_due(uint16_t target, uint16_t kind) {
    host_fault fault = host.setup.fault;
    if (fault == FAULT_NONE || fault == FAULT_SAME_GROUP || host.setup.fault_fired || target != FRONT) return false;
    return fault != FAULT_KIND || kind == FRONT_MARK;
}

static void spoil(evstep_input *input, host_copy *copy) {
    host_fault fault = host.setup.fault;
    host.setup.fault_fired = true;
    if (fault == FAULT_PAYLOAD) copy->bytes[0] ^= 0x10u;
    if (fault == FAULT_TIME) input->head.time_us ^= 1;
    if (fault == FAULT_KIND) input->head.kind = FRONT_ADDED;
    if (fault == FAULT_ORIGIN) copy->origin.offset += 8u;
}

static bool pick_delivery(uint16_t target, evlink_delivery *delivery, bool *due) {
    if (evlink_peek(host_links(), target, delivery) != EVLINK_OK) return false;
    *due = fault_due(target, delivery->kind);
    if (!*due || host.setup.fault != FAULT_SKIP) return true;
    evlink_take(host_links(), target);
    return evlink_peek(host_links(), target, delivery) == EVLINK_OK;
}

static bool take_link(uint16_t target) {
    evlink_delivery delivery;
    host_copy copy;
    bool due = false;
    evstep_input input = {target, true, &copy.origin, {0, 0, 0, 0, 0, 0}, copy.bytes};
    if (!pick_delivery(target, &delivery, &due) || delivery.record.head.len > KIT_PAYLOAD_MAX) return false;
    copy.origin = (rawfile_origin){delivery.record.system, delivery.record.head.seq, delivery.record.offset, 0};
    memcpy(copy.bytes, delivery.record.payload, delivery.record.head.len);
    input.head = (ev_head){delivery.record.head.len, delivery.kind, 0, host.next_seq[target], 0,
                           delivery.record.head.time_us};
    if (due) spoil(&input, &copy);
    if (!host_step(&input)) return false;
    if (!due || host.setup.fault != FAULT_DUPLICATE) evlink_take(host_links(), target);
    host.inbox_next[target] = true;
    return true;
}

static host_source source_of(uint16_t system) {
    evlink_delivery delivery;
    bool link = evlink_peek(host_links(), system, &delivery) == EVLINK_OK;
    bool inbox = system == FRONT && host.inbox_count > 0;
    if (link && inbox) return host.inbox_next[system] ? SOURCE_INBOX : SOURCE_LINK;
    if (inbox) return SOURCE_INBOX;
    return link ? SOURCE_LINK : SOURCE_NONE;
}

typedef enum host_turn { TURN_IDLE = 0, TURN_TOOK, TURN_CLOSE, TURN_FAIL } host_turn;

static host_turn turn(uint16_t system, uint32_t *steps) {
    host_source source = source_of(system);
    bool took;
    if (source == SOURCE_NONE) return TURN_IDLE;
    if (!host_fits(system)) return TURN_CLOSE;
    took = source == SOURCE_INBOX ? take_inbox() : take_link(system);
    if (!took) return TURN_FAIL;
    (*steps)++;
    host.last_system = system;
    if (host.refused || *steps >= host.setup.group_steps) return TURN_CLOSE;
    return TURN_TOOK;
}

static host_turn round_of(uint32_t *steps) {
    uint16_t systems = evplan_system_count(&host.plan);
    uint16_t first = host.last_system;
    bool took = false;
    uint16_t index;
    for (index = 1; index <= systems; index++) {
        host_turn result = turn((uint16_t)((first + index) % systems), steps);
        if (result == TURN_CLOSE || result == TURN_FAIL) return result;
        if (result == TURN_TOOK) took = true;
    }
    return took ? TURN_TOOK : TURN_IDLE;
}

uint32_t host_run(void) {
    uint32_t steps = 0;
    host_turn result = TURN_TOOK;
    while (result == TURN_TOOK) result = round_of(&steps);
    if (result == TURN_FAIL || !host_commit()) return UINT32_MAX;
    return steps;
}

bool host_run_idle(void) {
    uint32_t steps;
    uint32_t rounds;
    for (rounds = 0; rounds < 1000; rounds++) {
        steps = host_run();
        if (steps == UINT32_MAX) return false;
        if (steps == 0) return true;
    }
    return false;
}

static bool same_group_delivery(void) {
    rawfile_record record;
    unsigned char payload[KIT_PAYLOAD_MAX];
    rawfile_origin origin;
    evstep_input input = {TALLY, true, &origin, {0, COUNT_ADD, 0, 0, 0, 0}, payload};
    uint32_t place = host.last_start;
    memset(&record, 0, sizeof record);
    host.setup.fault_fired = true;
    while (place < host.used && rawfile_parse(host_area + place, host.used - place, place, &record)) {
        if (record.head.kind == FRONT_ADD && record.type == RAWFILE_EVENT) break;
        place += record.size;
    }
    if (place >= host.used || record.head.len > sizeof payload) return false;
    memcpy(payload, record.payload, record.head.len);
    origin = (rawfile_origin){FRONT + 1u, record.head.seq, host_synced_end() + place, 0};
    input.head.len = record.head.len;
    input.head.seq = host.next_seq[TALLY];
    input.head.time_us = record.head.time_us;
    return host_step(&input);
}

static _Alignas(8) unsigned char rest[KIT_SLOT_BYTES];

static bool move_rest(uint32_t first, uint32_t end) {
    memset(host_area, 0, end + RAWFILE_COMMIT_BYTES);
    memcpy(host_area, rest, end - first);
    host.used = end - first;
    return host_commit();
}

bool host_cut_step(const kit_ask *ask, bool keep_rest) {
    uint32_t end;
    rawfile_record input;
    if (!host_commit() || !host_push(ask)) return false;
    if (!take_inbox() || !rawfile_parse(host_area, host.used, 0, &input)) return false;
    end = host.used;
    memcpy(rest, host_area + input.size, end - input.size);
    if (!host_commit_bytes(input.size)) return false;
    if (keep_rest) return move_rest(input.size, end);
    memset(host_area, 0, end + RAWFILE_COMMIT_BYTES);
    host.used = 0;
    return true;
}
