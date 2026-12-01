#include <string.h>

#include "systems/club/books/recon/src/recon_internal.h"

static void refuse(rx_emit_t *out, const ev_t *command, uint32_t match, uint8_t field, uint8_t reason) {
    recon_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.match = match;
    rejected.kind = field;
    rejected.reason = reason;
    recon_refuse(out, command, &rejected);
}

static uint8_t dissolve_problem(const recon_reads_t *reads, const recon_dissolve_t *decision) {
    const recon_match_t *match;
    uint8_t problem = recon_dissolve_problem(decision);
    if (problem != RECON_VALID) return problem;
    match = recon_match(reads->recon, decision->match);
    if (match == NULL) return RECON_REJECT_UNKNOWN;
    if (!recon_live(match)) return RECON_REJECT_DISSOLVED;
    if (recon_match_touches_closed(reads, decision->match)) return RECON_REJECT_CLOSED;
    if (RECON_POOL_BYTES - recon_pool_used(reads->recon) < decision->reason_len) return RECON_REJECT_TEXTS_FULL;
    return RECON_VALID;
}

void recon_react_dissolve(const recon_reads_t *reads, const ev_t *command, rx_emit_t *out) {
    recon_dissolve_t decision;
    uint8_t problem;
    if (!ev_get(command, recon_row(RECON_DISSOLVE), &decision, sizeof decision)) return;
    problem = dissolve_problem(reads, &decision);
    if (problem == RECON_VALID) {
        recon_emit(out, command, RECON_DISSOLVED, &decision, sizeof decision);
        return;
    }
    refuse(out, command, decision.match, 0, problem);
}

static bool same_part_of_stored(const recon_slice_t *slice, const bankbook_text_ref_t *ref,
                                const textparts_part_t *part) {
    textparts_part_t made;
    core_str_t stored = {(const char *)(slice->pool + ref->at), ref->received};
    if (!textparts_make(stored, part->part, &made)) return false;
    memcpy(made.owner, part->owner, sizeof made.owner);
    made.field = part->field;
    return memcmp(&made, part, sizeof made) == 0;
}

static bool applies_whole(const bankbook_text_ref_t *ref, const textparts_part_t *part) {
    char scratch[RECON_NOTE_MAX];
    textparts_state_t state = recon_ref_state(ref);
    if (textparts_apply(&state, scratch, ref->declared, part) == TEXTPARTS_REFUSED) return false;
    return (unsigned)part->part + 1u < (unsigned)part->n_parts || state.len == ref->declared;
}

static uint8_t text_problem(const recon_slice_t *slice, const textparts_part_t *part, uint32_t match) {
    const bankbook_text_ref_t *ref;
    if (match == 0 || !recon_part_fields_ok(part)) return RECON_REJECT_BAD_FIELD;
    if (recon_match(slice, match) == NULL) return RECON_REJECT_UNKNOWN;
    ref = &slice->refs[match - 1u][part->field - 1u];
    if (ref->declared == 0 || ref->declared > RECON_NOTE_MAX) return RECON_REJECT_TEXT_ORDER;
    if (recon_ref_complete(ref)) {
        return same_part_of_stored(slice, ref, part) ? RECON_NOTHING : RECON_REJECT_TEXT_DONE;
    }
    return applies_whole(ref, part) ? RECON_VALID : RECON_REJECT_TEXT_ORDER;
}

void recon_react_text(const recon_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    textparts_part_t part;
    uint32_t match = 0;
    uint8_t problem;
    if (!ev_get(command, recon_row(RECON_PUT_TEXT), &part, sizeof part)) return;
    if (!club_id_to_u32(part.owner, &match)) match = 0;
    problem = text_problem(slice, &part, match);
    if (problem == RECON_NOTHING) return;
    if (problem == RECON_VALID) {
        recon_emit(out, command, RECON_TEXT_SET, &part, sizeof part);
        return;
    }
    refuse(out, command, match, part.field, problem);
}
