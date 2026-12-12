#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

bool evstep_area_clear(const evstep_area *area) {
    return evstep_zero(area->bytes + area->used, (uint64_t)area->cap - area->used);
}

static uint64_t trail_to(evstep_trail *trail, const unsigned char *bytes, uint32_t upto) {
    while (upto - trail->covered >= EVSTEP_TRAIL_BLOCK) {
        trail->value = evstep_word_chain(trail->value, evstep_word_digest(bytes + trail->covered, EVSTEP_TRAIL_BLOCK));
        trail->covered += EVSTEP_TRAIL_BLOCK;
    }
    if (upto == trail->covered) return trail->value;
    return evstep_word_chain(trail->value, evstep_word_digest(bytes + trail->covered, upto - trail->covered));
}

static uint64_t region_digest(const evstep_work *work, evstep_trail *trail, uint32_t upto) {
    uint64_t digest = trail_to(trail, work->area->bytes, upto);
    if (work->guard.payload == NULL) return digest;
    return evstep_word_chain(digest, evstep_word_digest(work->guard.payload, work->guard.payload_len));
}

static bool region_holds(const evstep_work *work, uint32_t upto) {
    evstep_trail fresh = {.value = 0, .covered = work->guard.base};
    return region_digest(work, &fresh, upto) == work->guard.steps;
}

static uint32_t nearer(uint64_t left, uint32_t right) {
    return left < right ? (uint32_t)left : right;
}

static bool window_clean(evstep_work *work) {
    const unsigned char *bytes = work->area->bytes;
    uint32_t last = nearer((uint64_t)work->end + EVSTEP_GUARD_BYTES, work->area->cap);
    uint32_t known = nearer(work->guard.clean_to > work->end ? work->guard.clean_to : work->end, last);
    if (!evstep_zero(bytes + work->end, known - work->end)) return false;
    work->guard.unnamed = !evstep_zero(bytes + known, last - known);
    if (work->guard.unnamed) return false;
    work->guard.clean_to = last;
    return true;
}

void evstep_guard_open(evstep_work *work, uint32_t base, const unsigned char *payload, uint32_t payload_len) {
    work->guard.base = base;
    work->guard.trail = (evstep_trail){.value = 0, .covered = base};
    work->guard.payload = payload;
    work->guard.payload_len = payload == NULL ? 0 : payload_len;
    work->guard.clean_to = work->area->cap;
    work->guard.total_known = false;
    work->guard.plan_known = false;
    if (work->engine->check_states) evstep_plan_used(work->plan, &work->guard.used);
}

static void states_before(evstep_work *work, const unsigned char *owned, uint32_t owned_bytes) {
    evstep_tally tally = {.owned = owned, .owned_bytes = owned_bytes, .whole = !work->guard.total_known, .kept = 0,
                          .owned_terms = 0, .words = 0, .bytes = 0, .lifted = true,
                          .cache = {work->engine->pages, work->engine->page_count}};
    uint64_t kept;
    evstep_states_tally(work->plan, &tally);
    kept = tally.whole ? tally.kept : work->guard.total - tally.owned_terms;
    work->guard.owned = owned;
    work->guard.owned_bytes = owned_bytes;
    work->guard.states = evstep_word_close(kept, tally.bytes);
}

static bool states_hold(evstep_work *work) {
    evstep_tally tally = {.owned = work->guard.owned, .owned_bytes = work->guard.owned_bytes, .whole = true,
                          .kept = 0, .owned_terms = 0, .words = 0, .bytes = 0, .lifted = true,
                          .cache = {work->engine->pages, work->engine->page_count}};
    evstep_states_tally(work->plan, &tally);
    work->guard.total_known = false;
    if (evstep_word_close(tally.kept, tally.bytes) != work->guard.states) return false;
    work->guard.total = tally.kept + tally.owned_terms;
    work->guard.total_known = true;
    return true;
}

static void turn_states_before(evstep_work *work) {
    if (work->guard.watching == NULL) states_before(work, NULL, 0);
}

static bool turn_states_hold(evstep_work *work) {
    return work->guard.watching != NULL ? evstep_watch_turn_holds(work) : states_hold(work);
}

void evstep_guard_before(evstep_work *work) {
    turn_states_before(work);
    work->guard.steps = region_digest(work, &work->guard.trail, work->turn.first);
    work->guard.plan_changed = false;
    work->guard.plan_known = false;
    work->guard.unnamed = false;
    if (work->engine->scratch_bytes > 0) memset(work->engine->scratch, 0, work->engine->scratch_bytes);
}

static bool scratch_past_clear(const evstep_work *work) {
    const unsigned char *scratch = work->engine->scratch;
    if (work->engine->scratch_bytes <= work->turn.scratch_bytes) return true;
    return evstep_zero(scratch + work->turn.scratch_bytes, work->engine->scratch_bytes - work->turn.scratch_bytes);
}

ev_refusal evstep_guard_after(evstep_work *work) {
    if (!region_holds(work, work->turn.first)) return EV_REFUSED_SEAL_BROKEN;
    if (!window_clean(work)) return EV_REFUSED_INVALID_EMIT;
    if (!scratch_past_clear(work)) return EV_REFUSED_STATE_CHANGED;
    if (!turn_states_hold(work)) return EV_REFUSED_STATE_CHANGED;
    return EV_REFUSED_NONE;
}

static void fold_region_before(evstep_work *work) {
    work->guard.steps = region_digest(work, &work->guard.trail, work->end);
    if (!work->guard.plan_known) work->guard.plan = evstep_plan_now(work);
    work->guard.unnamed = false;
}

void evstep_guard_fold_watched(evstep_work *work, uint16_t number, const unsigned char *owned, uint32_t owned_bytes) {
    if (work->guard.watching == NULL) {
        evstep_guard_fold_before(work, owned, owned_bytes);
        return;
    }
    evstep_watch_fold_before(work, number, owned, owned_bytes);
    fold_region_before(work);
}

void evstep_guard_fold_before(evstep_work *work, const unsigned char *owned, uint32_t owned_bytes) {
    states_before(work, owned, owned_bytes);
    fold_region_before(work);
}

static bool fold_states_hold(evstep_work *work) {
    return work->guard.watching != NULL ? evstep_watch_fold_holds(work) : states_hold(work);
}

ev_refusal evstep_guard_fold_after(evstep_work *work) {
    work->guard.plan_known = false;
    if (evstep_plan_digest(work) != work->guard.plan) return EV_REFUSED_STATE_CHANGED;
    work->guard.plan_known = true;
    if (!region_holds(work, work->end)) return EV_REFUSED_SEAL_BROKEN;
    if (!window_clean(work)) return EV_REFUSED_INVALID_EMIT;
    if (!fold_states_hold(work)) return EV_REFUSED_STATE_CHANGED;
    return EV_REFUSED_NONE;
}

void evstep_check_rest(evstep_work *work) {
    const evstep_area *area = work->area;
    if (!evstep_zero(area->bytes + work->end, (uint64_t)area->cap - work->end)) {
        evstep_refuse_unnamed(work, EV_REFUSED_INVALID_EMIT);
    }
}
