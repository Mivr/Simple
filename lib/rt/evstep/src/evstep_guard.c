#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

bool evstep_zero(const unsigned char *bytes, uint64_t count) {
    uint64_t index = 0;
    for (; index + sizeof(uint64_t) <= count; index += sizeof(uint64_t)) {
        uint64_t word;
        memcpy(&word, bytes + index, sizeof word);
        if (word != 0) return false;
    }
    for (; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

bool evstep_area_clear(const evstep_area *area) {
    return evstep_zero(area->bytes + area->used, (uint64_t)area->cap - area->used);
}

static uint32_t trail_to(evstep_trail *trail, const unsigned char *bytes, uint32_t upto) {
    while (upto - trail->covered >= EVSTEP_TRAIL_BLOCK) {
        trail->value = evstep_mix(trail->value, rawfile_crc32c(bytes + trail->covered, EVSTEP_TRAIL_BLOCK));
        trail->covered += EVSTEP_TRAIL_BLOCK;
    }
    if (upto == trail->covered) return trail->value;
    return evstep_mix(trail->value, rawfile_crc32c(bytes + trail->covered, upto - trail->covered));
}

static uint32_t region_digest(const evstep_work *work, evstep_trail *trail) {
    uint32_t digest = trail_to(trail, work->area->bytes, work->turn.first);
    if (work->guard.payload == NULL) return digest;
    return evstep_mix(digest, rawfile_crc32c(work->guard.payload, work->guard.payload_len));
}

void evstep_guard_open(evstep_work *work, uint32_t base, const unsigned char *payload, uint32_t payload_len) {
    work->guard.base = base;
    work->guard.trail = (evstep_trail){.value = 0, .covered = base};
    work->guard.payload = payload;
    work->guard.payload_len = payload == NULL ? 0 : payload_len;
    if (work->engine->check_states) evstep_plan_used(work->plan, &work->guard.used);
}

void evstep_guard_before(evstep_work *work) {
    work->guard.states = evstep_states_digest(work->plan);
    work->guard.steps = region_digest(work, &work->guard.trail);
    work->guard.plan_changed = false;
    if (work->engine->scratch_bytes > 0) memset(work->engine->scratch, 0, work->engine->scratch_bytes);
}

static bool scratch_past_clear(const evstep_work *work) {
    const unsigned char *scratch = work->engine->scratch;
    if (work->engine->scratch_bytes <= work->turn.scratch_bytes) return true;
    return evstep_zero(scratch + work->turn.scratch_bytes, work->engine->scratch_bytes - work->turn.scratch_bytes);
}

ev_refusal evstep_guard_after(evstep_work *work) {
    evstep_trail fresh = {.value = 0, .covered = work->guard.base};
    const evstep_area *area = work->area;
    if (region_digest(work, &fresh) != work->guard.steps) return EV_REFUSED_SEAL_BROKEN;
    if (!evstep_zero(area->bytes + work->end, (uint64_t)area->cap - work->end)) return EV_REFUSED_INVALID_EMIT;
    if (!scratch_past_clear(work)) return EV_REFUSED_STATE_CHANGED;
    if (evstep_states_digest(work->plan) != work->guard.states) return EV_REFUSED_STATE_CHANGED;
    return EV_REFUSED_NONE;
}
