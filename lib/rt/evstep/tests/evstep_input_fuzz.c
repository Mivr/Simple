#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evstep/tests/kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_STEPS = 3, FUZZ_RAW_BYTES = 208, NARROW_ROOM = 64, NARROW_STEP = 128 };

typedef struct {
    uint8_t mode;
    uint8_t offset;
    uint8_t seq;
    uint8_t extra;
    const uint8_t *rest;
    uint32_t rest_bytes;
} fuzz_case;

typedef struct {
    evstep_rc results[FUZZ_STEPS];
    evstep_result steps[FUZZ_STEPS];
    uint32_t used;
} fuzz_outcome;

static lab_kit *fuzz_kit;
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

static void build_input(lab_kit *kit, const fuzz_case *fuzz, uint32_t step) {
    uint32_t form = ((fuzz->mode >> 1) % 3u + step) % 3u;
    if (form == 0) script_input(kit, fuzz);
    if (form == 1) raw_input(kit, fuzz);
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

static void check_cheats(lab_kit *kit, evstep_rc result) {
    bool caught = kit->engine.check_states && result == EVSTEP_REFUSED;
    require(!lab_remembered.cheated || caught);
    if (kit_plan_holds(kit)) return;
    require(lab_remembered.cheated && caught);
    kit_restore_plan(kit);
}

static void run_case(lab_kit *kit, const fuzz_case *fuzz, fuzz_outcome *outcome) {
    memset(outcome, 0, sizeof *outcome);
    kit_reset(kit);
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
        check_cheats(kit, outcome->results[step]);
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

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_case fuzz = {0, 0, 0, 0, NULL, 0};
    fuzz_outcome again;
    if (size < 4) return 0;
    if (fuzz_kit == NULL) fuzz_kit = kit_open(&lab_application, EVWIRE_STRICT);
    require(fuzz_kit->built == EVPLAN_OK);
    fuzz = (fuzz_case){data[0], data[1], data[2], data[3], data + 4, (uint32_t)(size - 4u > 4096u ? 4096u : size - 4u)};
    run_case(fuzz_kit, &fuzz, &first_outcome);
    memcpy(first_area, fuzz_kit->area.bytes, KIT_AREA_BYTES);
    run_case(fuzz_kit, &fuzz, &again);
    require(memcmp(first_area, fuzz_kit->area.bytes, KIT_AREA_BYTES) == 0);
    require(memcmp(&first_outcome, &again, sizeof again) == 0);
    kit_reset(fuzz_kit);
    fold_raw(fuzz_kit, &fuzz);
    return 0;
}
