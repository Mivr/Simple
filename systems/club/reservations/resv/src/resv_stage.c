#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static bool stage_continues(const resv_stage_t *st, const textparts_part_t *p, uint8_t kind) {
    return st->kind == kind && st->field == p->field && resv_same_id(st->owner, p->owner) &&
           st->state.n_parts == p->n_parts && st->state.next_part == p->part && p->part > 0;
}

static bool prefix_bytes(core_str_t stored, uint8_t parts, size_t *bytes) {
    textparts_part_t made;
    uint8_t k;
    *bytes = 0;
    for (k = 0; k < parts; k++) {
        if (!textparts_make(stored, k, &made)) return false;
        *bytes += made.len;
    }
    return true;
}

uint8_t resv_text_mode(const resv_texts_t *t, const textparts_part_t *p, uint8_t kind, bool may_prime,
                       size_t *base) {
    core_str_t stored;
    *base = 0;
    if (stage_continues(&t->stage, p, kind)) {
        *base = t->stage.state.len;
        return RESV_MODE_CONTINUE;
    }
    if (p->part == 0) return RESV_MODE_START;
    if (!may_prime) return RESV_MODE_NONE;
    stored = resv_blob_text(t, p->owner, kind, p->field);
    if (textparts_count(stored) != p->n_parts || !prefix_bytes(stored, p->part, base)) return RESV_MODE_NONE;
    return RESV_MODE_PRIME;
}

bool resv_part_matches_stored(core_str_t stored, const textparts_part_t *p) {
    textparts_part_t made;
    if (textparts_count(stored) != p->n_parts || !textparts_make(stored, p->part, &made)) return false;
    return made.len == p->len && memcmp(made.text, p->text, sizeof made.text) == 0;
}
