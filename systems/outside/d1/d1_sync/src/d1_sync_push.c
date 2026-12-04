#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

static const uint64_t hash_basis = 0xcbf29ce484222325u;
static const uint64_t hash_prime = 0x100000001b3u;

static uint64_t notes_hash(core_str_t notes) {
    uint64_t hash = hash_basis;
    if (notes.ptr == NULL) return hash;
    for (size_t place = 0; place < notes.len; place++) {
        hash ^= (uint8_t)notes.ptr[place];
        hash *= hash_prime;
    }
    return hash;
}

bool d1_sync_change_arg(const outside_venue_outbound *change, uint8_t rounds, d1_arg_change *out) {
    const outside_venue_request *request;
    if (change == NULL || out == NULL) return false;
    request = &change->request;
    memset(out, 0, sizeof *out);
    out->change = request->change;
    out->rounds = rounds;
    out->kind = request->kind;
    out->fields = request->fields;
    out->texts = request->texts;
    memcpy(out->resv, request->resv, sizeof out->resv);
    memcpy(out->table, request->table, sizeof out->table);
    out->notes_hash = notes_hash(change->text[RESERVATIONS_FIELD_NOTES - 1]);
    out->arrival_min = request->arrival_min;
    out->party = request->party;
    return true;
}

bool d1_sync_pick_push(const d1_sync_sync *sync, const outside_venue_venue *venue, const d1_sync_clock *clock,
                       d1_started *chosen) {
    outside_venue_outbound change;
    d1_arg_change arg;
    bool same;
    if (sync->configured == 0 || !outside_venue_next_outbound(venue, &change)) return false;
    same = change.request.change == sync->push_change;
    if (same && !d1_sync_count_over(sync, D1_SYNC_COUNT_PUSH, clock->step_s)) return false;
    if (!d1_sync_change_arg(&change, same ? sync->push_rounds : 0u, &arg) || arg.change == 0) return false;
    chosen->operation = same && sync->push_phase == D1_SYNC_PHASE_PUSH ? (uint16_t)D1_OP_PUSH : (uint16_t)D1_OP_CHECK;
    memcpy(chosen->arg, &arg, sizeof arg);
    return true;
}
