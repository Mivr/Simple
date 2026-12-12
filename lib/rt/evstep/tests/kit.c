#include "lib/rt/evstep/tests/kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static lab_kit the_kit;

const int64_t kit_time = 1767225600123456;

void kit_restore_plan(lab_kit *kit) {
    memcpy(&kit->plan, &kit->pristine_plan, sizeof kit->plan);
    memcpy(kit->kinds, kit->pristine_kinds, sizeof kit->kinds);
    memcpy(kit->refs, kit->pristine_refs, sizeof kit->refs);
    memcpy(kit->instances, kit->pristine_instances, sizeof kit->instances);
}

bool kit_plan_holds(const lab_kit *kit) {
    if (memcmp(&kit->plan, &kit->pristine_plan, sizeof kit->plan) != 0) return false;
    if (memcmp(kit->kinds, kit->pristine_kinds, sizeof kit->kinds) != 0) return false;
    if (memcmp(kit->refs, kit->pristine_refs, sizeof kit->refs) != 0) return false;
    return memcmp(kit->instances, kit->pristine_instances, sizeof kit->instances) == 0;
}

static void keep_pristine(lab_kit *kit) {
    memcpy(&kit->pristine_plan, &kit->plan, sizeof kit->plan);
    memcpy(kit->pristine_kinds, kit->kinds, sizeof kit->kinds);
    memcpy(kit->pristine_refs, kit->refs, sizeof kit->refs);
    memcpy(kit->pristine_instances, kit->instances, sizeof kit->instances);
}

void evstep_kit_reset(lab_kit *kit) {
    kit_restore_plan(kit);
    memset(kit->arena, KIT_GUARD, sizeof kit->arena);
    memset(kit->arena + KIT_GUARD_BYTES, 0, KIT_AREA_BYTES);
    memset(kit->scratch, KIT_GUARD, sizeof kit->scratch);
    memset(kit->scratch + KIT_GUARD_BYTES, KIT_SCRATCH_FILL, KIT_SCRATCH_BYTES);
    lab_reset_memory();
    lab_remembered.plan = &kit->plan;
    evplan_clear_states(&kit->plan, LAB_SYSTEM);
    evplan_clear_states(&kit->plan, POST_SYSTEM);
    memset(kit->pages, 0, sizeof kit->pages);
    kit->watching.known = false;
    kit->watching.zero_bytes = NULL;
    kit->engine = (evstep_engine){.plan = &kit->plan, .scratch = kit->scratch + KIT_GUARD_BYTES,
                                  .scratch_bytes = KIT_SCRATCH_BYTES, .check_states = true, .pages = kit->pages,
                                  .page_count = KIT_PAGES, .watching = kit->watch ? &kit->watching : NULL};
    kit->area = (evstep_area){.bytes = kit->arena + KIT_GUARD_BYTES, .used = 0, .cap = KIT_AREA_BYTES};
}

lab_kit *evstep_kit_open(const ev_application *application, evwire_mode mode) {
    evplan_args args = {.application = application, .mode = mode};
    memset(&the_kit, 0, sizeof the_kit);
    lab_reset_memory();
    args.tables = (evplan_tables){.kinds = the_kit.kinds, .kind_cap = KIT_KINDS, .refs = the_kit.refs,
                                  .ref_cap = KIT_REFS, .instances = the_kit.instances, .instance_cap = KIT_INSTANCES};
    the_kit.built = evplan_build(&the_kit.plan, &args, &the_kit.report);
    keep_pristine(&the_kit);
    evstep_kit_reset(&the_kit);
    lab_remembered.cheats = true;
    return &the_kit;
}

static void set_input(lab_kit *kit, uint16_t kind, uint32_t len) {
    kit->input = (evstep_input){.system = LAB_SYSTEM, .stored = false, .origin = NULL, .payload = kit->payload};
    kit->input.head = (ev_head){.len = len, .kind = kind, .reserved = 0, .seq = KIT_SEQ, .cause = 0,
                                .time_us = kit_time};
}

void kit_go(lab_kit *kit, const probe_go *order, const unsigned char *tail) {
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, order, sizeof *order);
    if (tail != NULL && order->script_bytes > 0) memcpy(kit->payload + sizeof *order, tail, order->script_bytes);
    set_input(kit, PROBE_GO, (uint32_t)sizeof *order + order->script_bytes);
}

void kit_started(lab_kit *kit, uint64_t starts) {
    ev_started started = {.starts = starts};
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, &started, sizeof started);
    set_input(kit, EV_KIND_STARTED, sizeof started);
}

void kit_routed(lab_kit *kit, uint64_t value, uint64_t origin_seq) {
    desk_note note = {.value = value};
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, &note, sizeof note);
    set_input(kit, LAB_NOTE, sizeof note);
    kit->origin = (rawfile_origin){.system = POST_SYSTEM + 1, .seq = origin_seq, .offset = 4096};
    kit->input.origin = &kit->origin;
    kit->input.stored = true;
}

evstep_rc kit_run(lab_kit *kit) {
    return evstep_run(&kit->engine, &kit->input, &kit->area, &kit->result);
}

evstep_rc kit_act(lab_kit *kit, uint16_t act, uint16_t arg) {
    probe_go order = {.act = act, .arg = arg, .script_bytes = 0, .reserved = 0};
    kit_go(kit, &order, NULL);
    return kit_run(kit);
}

static bool filled(const unsigned char *bytes, uint32_t count, unsigned char value) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != value) return false;
    }
    return true;
}

bool kit_guards_hold(const lab_kit *kit) {
    if (!filled(kit->arena, KIT_GUARD_BYTES, KIT_GUARD)) return false;
    if (!filled(kit->arena + KIT_GUARD_BYTES + KIT_AREA_BYTES, KIT_GUARD_BYTES, KIT_GUARD)) return false;
    if (!filled(kit->scratch, KIT_GUARD_BYTES, KIT_GUARD)) return false;
    if (!filled(kit->scratch + KIT_GUARD_BYTES + KIT_SCRATCH_BYTES, KIT_GUARD_BYTES, KIT_GUARD)) return false;
    return lab_state_guards_hold();
}

bool kit_zero_from(const lab_kit *kit, uint32_t offset) {
    if (offset > KIT_AREA_BYTES) return false;
    return filled(kit->area.bytes + offset, KIT_AREA_BYTES - offset, 0);
}

bool kit_walk_area(const lab_kit *kit, kit_walk *walk) {
    uint32_t offset = kit->result.start;
    walk->count = 0;
    while (offset < kit->area.used) {
        rawfile_record *record;
        if (walk->count >= KIT_RECORDS) return false;
        record = &walk->records[walk->count];
        if (!rawfile_parse(kit->area.bytes + offset, kit->area.used - offset, offset, record)) return false;
        offset += record->size;
        walk->count++;
    }
    return offset == kit->area.used;
}

uint32_t kit_input_record(const lab_kit *kit, unsigned char *place, uint32_t cap) {
    rawfile_event event = {.system = (uint16_t)(kit->input.system + 1u), .origin = kit->input.origin};
    uint32_t size;
    uint32_t payload_at = kit->input.origin == NULL ? 48u : 64u;
    event.head = kit->input.head;
    event.head.cause = 0;
    size = rawfile_put_event(place, cap, &event);
    if (size == 0) return 0;
    memcpy(place + payload_at, kit->input.payload, kit->input.head.len);
    return rawfile_seal(place, size) ? size : 0;
}

bool kit_refusal(const lab_kit *kit, ev_head *head, ev_step_refused *refusal) {
    static _Alignas(8) unsigned char expected[KIT_INPUT_BYTES + 64];
    uint32_t input_bytes = kit_input_record(kit, expected, sizeof expected);
    uint32_t offset_at_refusal = kit->result.start + input_bytes;
    rawfile_record record;
    if (input_bytes == 0 || offset_at_refusal > kit->area.used) return false;
    if (!rawfile_parse(kit->area.bytes + offset_at_refusal, kit->area.used - offset_at_refusal, offset_at_refusal, &record)) return false;
    if (record.type != RAWFILE_EVENT || record.head.len != sizeof *refusal) return false;
    *head = record.head;
    memcpy(refusal, record.payload, sizeof *refusal);
    return true;
}

static bool refusal_head_holds(const lab_kit *kit, const ev_head *head) {
    if (head->kind != EV_KIND_STEP_REFUSED || head->reserved != 0) return false;
    if (head->seq != kit->input.head.seq + 1u || head->cause != kit->input.head.seq) return false;
    return head->time_us == kit->input.head.time_us;
}

bool kit_refused_cleanly(const lab_kit *kit) {
    static _Alignas(8) unsigned char expected[KIT_INPUT_BYTES + 64];
    uint32_t input_bytes = kit_input_record(kit, expected, sizeof expected);
    ev_head head;
    ev_step_refused refusal;
    uint32_t start = kit->result.start;
    if (input_bytes == 0 || kit->area.used != start + input_bytes + EV_STEP_REFUSAL_BYTES) return false;
    if (memcmp(kit->area.bytes + start, expected, input_bytes) != 0) return false;
    if (!kit_refusal(kit, &head, &refusal) || !refusal_head_holds(kit, &head)) return false;
    if (kit->result.records != 2 || kit->result.bytes != input_bytes + EV_STEP_REFUSAL_BYTES) return false;
    if (kit->result.next_seq != kit->input.head.seq + 2u) return false;
    return kit_zero_from(kit, kit->area.used) && kit_guards_hold(kit);
}

bool kit_second_at(const kit_walk *walk, uint32_t index, probe_second *second) {
    if (index >= walk->count || walk->records[index].head.kind != PROBE_SECOND) return false;
    memcpy(second, walk->records[index].payload, sizeof *second);
    return true;
}
