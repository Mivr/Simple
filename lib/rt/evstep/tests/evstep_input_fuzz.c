#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/evstep/tests/kit.h"
#include "lib/rt/evstep/tests/routed_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_STEPS = 3, FUZZ_RAW_BYTES = 208, NARROW_ROOM = 64, NARROW_STEP = 128, RAW_FORM = 1 };

enum {
    GUARD_OPS = 24,
    GUARD_OP_BYTES = 8,
    OWNED_SPAN_MOST = 40,
    OWNED_TO_THE_END = 200,
    MOST_STATES = 4,
    WRITE_BETWEEN = 1,
    WRITE_DURING = 2,
    GUARD_REGION_WORDS = 400,
    GUARD_PAYLOAD_MOST = 64,
    FLIP_MASK = 0x41
};

typedef struct fuzz_case {
    uint8_t mode;
    uint8_t offset;
    uint8_t seq;
    uint8_t extra;
    const uint8_t *rest;
    uint32_t rest_bytes;
} fuzz_case;

typedef struct fuzz_outcome {
    evstep_rc results[FUZZ_STEPS];
    evstep_result steps[FUZZ_STEPS];
    uint32_t used;
} fuzz_outcome;

typedef struct fuzz_state {
    unsigned char *bytes;
    uint32_t count;
} fuzz_state;

typedef struct guard_model {
    fuzz_state states[MOST_STATES];
    uint32_t count;
    uint32_t first;
    uint32_t payload_len;
    bool primed;
} guard_model;

typedef struct guard_call {
    bool fold;
    uint32_t where;
    const fuzz_state *owned;
    uint32_t owned_at;
    uint32_t owned_bytes;
} guard_call;

typedef struct guard_write {
    unsigned char *place;
    bool state;
    ev_refusal expected;
} guard_write;

static lab_kit *fuzz_kit;
static evstep_work guard_work;
static guard_model model;
static kit_walk fuzz_walk;
static _Alignas(8) unsigned char first_area[KIT_AREA_BYTES];
static fuzz_outcome first_outcome;

static const int64_t fuzz_times[4] = {1767225600123456, INT64_MIN, -1, INT64_MAX};

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t rest_up_to(const fuzz_case *fuzz, uint32_t cap) {
    return fuzz->rest_bytes < cap ? fuzz->rest_bytes : cap;
}

static void script_input(lab_kit *kit, const fuzz_case *fuzz) {
    probe_go order = {.act = GO_SCRIPT, .arg = fuzz->extra, .script_bytes = 0, .reserved = 0};
    order.script_bytes = (uint16_t)rest_up_to(fuzz, GO_SCRIPT_MAX);
    kit_go(kit, &order, fuzz->rest);
}

static void raw_input(lab_kit *kit, const fuzz_case *fuzz) {
    probe_go order = {.act = GO_QUIET, .arg = 0, .script_bytes = 0, .reserved = 0};
    uint32_t bytes = rest_up_to(fuzz, FUZZ_RAW_BYTES);
    kit_go(kit, &order, NULL);
    memset(kit->payload, 0, sizeof kit->payload);
    if (bytes > 0) memcpy(kit->payload, fuzz->rest, bytes);
    kit->input.head.len = bytes;
}

static void other_input(lab_kit *kit, const fuzz_case *fuzz) {
    uint64_t value = 0;
    memcpy(&value, fuzz->rest, rest_up_to(fuzz, sizeof value));
    if ((fuzz->mode & 1u) == 0) kit_started(kit, value);
    else kit_routed(kit, value % 2000u, fuzz->extra);
}

static uint32_t form_of(const fuzz_case *fuzz, uint32_t step) {
    return ((fuzz->mode >> 1) % 3u + step) % 3u;
}

static bool scripted_up_to(const fuzz_case *fuzz, uint32_t step) {
    if ((fuzz->extra & 0x0Fu) == 0x0Fu) return false;
    for (uint32_t earlier = 0; earlier <= step; earlier++) {
        if (form_of(fuzz, earlier) == RAW_FORM) return false;
    }
    return true;
}

static void build_input(lab_kit *kit, const fuzz_case *fuzz, uint32_t step) {
    uint32_t form = form_of(fuzz, step);
    if (form == 0) script_input(kit, fuzz);
    if (form == RAW_FORM) raw_input(kit, fuzz);
    if (form == 2) other_input(kit, fuzz);
    kit->input.head.time_us = fuzz_times[(fuzz->mode >> 3) & 3u];
    kit->input.head.seq = 1u + fuzz->seq;
    if ((fuzz->mode & 0x20u) != 0) kit->input.stored = true;
    if ((fuzz->extra & 0x0Fu) == 0x0Fu) kit->input.head.kind = (uint16_t)(fuzz->seq | (fuzz->extra << 8));
}

static void check_done_record(const lab_kit *kit, uint32_t index) {
    const rawfile_record *record = &fuzz_walk.records[index];
    require(record->head.seq == kit->input.head.seq + index);
    require(record->head.time_us == kit->input.head.time_us);
    require(record->system == LAB_SYSTEM + 1u);
    if (index == 0) {
        require(record->head.cause == 0 && record->head.kind == kit->input.head.kind);
        require((record->type == RAWFILE_RECEIVED) == (kit->input.origin != NULL));
        return;
    }
    require(record->type == RAWFILE_EVENT);
    require(record->head.cause >= kit->input.head.seq && record->head.cause < record->head.seq);
}

static uint64_t reservation_of(const lab_kit *kit) {
    uint64_t bound = evplan_step_bound(&kit->plan, LAB_SYSTEM, kit->input.head.kind, kit->input.origin != NULL);
    return bound == 0 ? LAB_STEP_BYTES : bound + EV_STEP_REFUSAL_BYTES;
}

static void check_room(const lab_kit *kit, evstep_rc result, uint32_t used_before) {
    uint64_t room = (uint64_t)kit->area.cap - used_before;
    if (result == EVSTEP_DONE || result == EVSTEP_REFUSED) {
        require(room >= reservation_of(kit) && kit->area.used - used_before <= reservation_of(kit));
    }
    if (result == EVSTEP_NOT_INPUT || result == EVSTEP_INVALID) require(room >= reservation_of(kit));
    if (result == EVSTEP_NO_ROOM) require(room < reservation_of(kit));
}

static void check_step(const lab_kit *kit, evstep_rc result, uint32_t used_before) {
    check_room(kit, result, used_before);
    require(kit_guards_hold(kit));
    require(kit_zero_from(kit, kit->area.used));
    if (result != EVSTEP_DONE && result != EVSTEP_REFUSED) {
        require(result <= EVSTEP_INVALID && kit->area.used == used_before);
        return;
    }
    require(kit->result.start == used_before);
    if (result == EVSTEP_REFUSED) {
        require(kit->result.reason > EV_REFUSED_NONE && kit->result.reason <= EV_REFUSED_BLOB_WINDOWS);
        require(kit_refused_cleanly(kit));
        return;
    }
    require(kit_walk_area(kit, &fuzz_walk) && fuzz_walk.count == kit->result.records);
    for (uint32_t index = 0; index < fuzz_walk.count; index++) check_done_record(kit, index);
}

static bool memory_refusal(const lab_kit *kit, evstep_rc result) {
    if (result != EVSTEP_REFUSED) return false;
    return kit->result.reason == EV_REFUSED_STATE_CHANGED || kit->result.reason == EV_REFUSED_SEAL_BROKEN;
}

static void check_cheats(lab_kit *kit, evstep_rc result, bool scripted) {
    bool caught = kit->engine.check_states && result == EVSTEP_REFUSED;
    require(!lab_remembered.cheated || caught);
    require(!scripted || lab_remembered.cheated || !memory_refusal(kit, result));
    if (kit_plan_holds(kit)) return;
    require(lab_remembered.cheated && caught);
    kit_restore_plan(kit);
}

static void run_case(lab_kit *kit, const fuzz_case *fuzz, fuzz_outcome *outcome) {
    memset(outcome, 0, sizeof *outcome);
    evstep_kit_reset(kit);
    kit->engine.check_states = (fuzz->mode & 0x40u) != 0;
    kit->area.used = (uint32_t)(fuzz->offset % 16u) * 8u;
    if ((fuzz->mode & 0x80u) != 0) kit->area.cap = kit->area.used + NARROW_ROOM + (fuzz->offset >> 4) * NARROW_STEP;
    lab_remembered.cheats = kit->engine.check_states && kit->area.cap == KIT_AREA_BYTES;
    for (uint32_t step = 0; step < FUZZ_STEPS; step++) {
        uint32_t used_before = kit->area.used;
        build_input(kit, fuzz, step);
        if (step > 0) kit->input.head.seq = 1u + fuzz->seq + 64u * step;
        lab_remembered.cheated = false;
        outcome->results[step] = kit_run(kit);
        check_step(kit, outcome->results[step], used_before);
        check_cheats(kit, outcome->results[step], scripted_up_to(fuzz, step));
        if (outcome->results[step] == EVSTEP_DONE || outcome->results[step] == EVSTEP_REFUSED) {
            memcpy(&outcome->steps[step], &kit->result, sizeof kit->result);
        }
    }
    outcome->used = kit->area.used;
}

static void fold_raw(lab_kit *kit, const fuzz_case *fuzz) {
    ev_head head = {.len = rest_up_to(fuzz, FUZZ_RAW_BYTES), .kind = PROBE_FIRST, .reserved = 0, .seq = fuzz->seq,
                    .cause = 0, .time_us = 0};
    if ((fuzz->extra & 1u) != 0) head.kind = (uint16_t)(PROBE_GO + (fuzz->extra >> 1) % 6u);
    memset(kit->payload, 0, sizeof kit->payload);
    if (head.len > 0) memcpy(kit->payload, fuzz->rest, head.len);
    for (uint32_t round = 0; round < 40u; round++) evstep_fold(&kit->plan, LAB_SYSTEM, &head, kit->payload);
    require(lab_seen_state()->count <= 40u && kit_guards_hold(kit));
}

static void open_guards(lab_kit *kit) {
    evstep_begin(&guard_work, &kit->engine, &kit->area, LAB_SYSTEM);
    evstep_guard_open(&guard_work, 0, kit->payload, model.payload_len);
    guard_work.turn.first = model.first;
    guard_work.end = model.first;
    model.primed = false;
}

static void find_states(const evplan *plan) {
    model.count = 0;
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        for (uint16_t number = 0; number < evplan_instance_count(plan, system); number++) {
            const evplan_instance *instance = evplan_instance_at(plan, system, number);
            if (instance->state == NULL || instance->module->state_bytes == 0 || model.count == MOST_STATES) continue;
            model.states[model.count] = (fuzz_state){.bytes = instance->state, .count = instance->module->state_bytes};
            model.count++;
        }
    }
}

static unsigned char *plan_end(lab_kit *kit, uint8_t region) {
    const evplan_counts *used = &guard_work.guard.used;
    void *object = &kit->plan;
    void *kinds = kit->kinds;
    void *refs = kit->refs;
    void *instances = kit->instances;
    unsigned char *object_bytes = object;
    unsigned char *kind_bytes = kinds;
    unsigned char *ref_bytes = refs;
    unsigned char *instance_bytes = instances;
    if (region % 4u == 0) return object_bytes + sizeof kit->plan - 1u;
    if (region % 4u == 1) return kind_bytes + used->kinds * sizeof kit->kinds[0] - 1u;
    if (region % 4u == 2) return ref_bytes + used->refs * sizeof kit->refs[0] - 1u;
    return instance_bytes + used->instances * sizeof kit->instances[0] - 1u;
}

static uint32_t pair_of(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8;
}

static guard_call call_of(const uint8_t *operation) {
    const fuzz_state *owned = &model.states[operation[4] % model.count];
    guard_call call = {.fold = (operation[0] & 1u) != 0, .where = (uint32_t)(operation[0] >> 1) % 3u, .owned = owned,
                       .owned_at = pair_of(operation + 5) % owned->count,
                       .owned_bytes = 1u + operation[7] % OWNED_SPAN_MOST};
    if (operation[7] >= OWNED_TO_THE_END) call.owned_bytes = UINT32_MAX;
    return call;
}

static guard_write write_of(lab_kit *kit, const uint8_t *operation, bool fold) {
    uint32_t target = (uint32_t)(operation[0] >> 3) % 4u;
    uint32_t step_at = pair_of(operation + 2) % (model.first + 1u);
    const fuzz_state *chosen = &model.states[operation[1] % model.count];
    guard_write write = {chosen->bytes + pair_of(operation + 2) % chosen->count, true, EV_REFUSED_STATE_CHANGED};
    if (target == 1 && fold) write = (guard_write){plan_end(kit, operation[1]), false, EV_REFUSED_STATE_CHANGED};
    if (target == 2 && step_at < model.first) {
        write = (guard_write){kit->area.bytes + step_at, false, EV_REFUSED_SEAL_BROKEN};
    }
    if (target == 3) write = (guard_write){kit->payload + operation[2] % model.payload_len, false, EV_REFUSED_SEAL_BROKEN};
    return write;
}

static bool within(const guard_call *call, const unsigned char *place) {
    uintptr_t first = (uintptr_t)(call->owned->bytes + call->owned_at);
    uint32_t room = call->owned->count - call->owned_at;
    uint32_t bytes = call->owned_bytes < room ? call->owned_bytes : room;
    return (uintptr_t)place >= first && (uintptr_t)place < first + bytes;
}

static ev_refusal guard_around(const guard_call *call, unsigned char *during) {
    if (call->fold) evstep_guard_fold_before(&guard_work, call->owned->bytes + call->owned_at, call->owned_bytes);
    else evstep_guard_before(&guard_work);
    if (during != NULL) *during ^= FLIP_MASK;
    return call->fold ? evstep_guard_fold_after(&guard_work) : evstep_guard_after(&guard_work);
}

static bool refused_by(const guard_call *call, const guard_write *write) {
    if (call->where == WRITE_DURING) return !(call->fold && write->state && within(call, write->place));
    return call->where == WRITE_BETWEEN && write->state && model.primed;
}

static void guard_step(lab_kit *kit, const uint8_t *operation) {
    guard_call call = call_of(operation);
    guard_write write = write_of(kit, operation, call.fold);
    bool between = call.where == WRITE_BETWEEN && write.state;
    bool during = call.where == WRITE_DURING;
    bool refused = refused_by(&call, &write);
    ev_refusal reason;
    if (between) *write.place ^= FLIP_MASK;
    reason = guard_around(&call, during ? write.place : NULL);
    if (during && !write.state) *write.place ^= FLIP_MASK;
    require(reason == (refused ? write.expected : EV_REFUSED_NONE));
    if (refused) open_guards(kit);
    else model.primed = true;
}

static void guard_sequence(lab_kit *kit, const fuzz_case *fuzz) {
    uint32_t operations = fuzz->rest_bytes / GUARD_OP_BYTES;
    evstep_kit_reset(kit);
    find_states(&kit->plan);
    require(model.count > 0);
    model.first = ((uint32_t)fuzz->seq * 13u % GUARD_REGION_WORDS) * 8u;
    model.payload_len = 1u + fuzz->offset % GUARD_PAYLOAD_MOST;
    for (uint32_t index = 0; index < model.first; index++) kit->area.bytes[index] = (unsigned char)(fuzz->extra + index * 31u);
    for (uint32_t index = 0; index < model.payload_len; index++) kit->payload[index] = (unsigned char)(fuzz->mode + index);
    open_guards(kit);
    for (uint32_t index = 0; index < operations && index < GUARD_OPS; index++) {
        guard_step(kit, fuzz->rest + index * GUARD_OP_BYTES);
    }
    require(kit_guards_hold(kit) && kit_plan_holds(kit));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_case fuzz = {0, 0, 0, 0, NULL, 0};
    fuzz_outcome again;
    if (size < 4) return 0;
    if (fuzz_kit == NULL) fuzz_kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    require(fuzz_kit->built == EVPLAN_OK);
    fuzz = (fuzz_case){data[0], data[1], data[2], data[3], data + 4, (uint32_t)(size - 4u > 4096u ? 4096u : size - 4u)};
    run_case(fuzz_kit, &fuzz, &first_outcome);
    memcpy(first_area, fuzz_kit->area.bytes, KIT_AREA_BYTES);
    run_case(fuzz_kit, &fuzz, &again);
    require(memcmp(first_area, fuzz_kit->area.bytes, KIT_AREA_BYTES) == 0);
    require(memcmp(&first_outcome, &again, sizeof again) == 0);
    evstep_kit_reset(fuzz_kit);
    fold_raw(fuzz_kit, &fuzz);
    guard_sequence(fuzz_kit, &fuzz);
    routed_model_run(data, size);
    return 0;
}
