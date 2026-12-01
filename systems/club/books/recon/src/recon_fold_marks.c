#include "systems/club/books/recon/src/recon_internal.h"

static uint8_t *unbalanced_slot(recon_slice_t *slice, uint8_t kind, uint32_t ref) {
    if (ref == 0 || ref > recon_subject_cap(kind)) return NULL;
    switch (kind) {
    case RECON_LINE: return &slice->line_unbalanced[ref - 1u];
    case RECON_CASH: return &slice->cash_unbalanced[ref - 1u];
    case RECON_INVOICE: return &slice->invoice_unbalanced[ref - 1u];
    case RECON_REQUEST: return &slice->request_unbalanced[ref - 1u];
    default: return NULL;
    }
}

static void step(uint8_t *counter, bool up) {
    if (counter == NULL) return;
    if (up && *counter < RECON_UNBALANCED_MAX) *counter = (uint8_t)(*counter + 1u);
    if (!up && *counter > 0) *counter = (uint8_t)(*counter - 1u);
}

static recon_month_t *insert_month(recon_slice_t *slice, int32_t month_day) {
    uint32_t used = recon_months_used(slice), position = used;
    if (used >= RECON_MONTHS_CAP) return NULL;
    while (position > 0 && slice->months[position - 1u].month_day > month_day) {
        slice->months[position] = slice->months[position - 1u];
        position--;
    }
    slice->months[position].month_day = month_day;
    slice->months[position].unbalanced = 0;
    slice->n_months = used + 1u;
    return &slice->months[position];
}

static recon_month_t *month_of(recon_slice_t *slice, int32_t month_day, bool create) {
    uint32_t used = recon_months_used(slice), position;
    for (position = 0; position < used; position++) {
        if (slice->months[position].month_day == month_day) return &slice->months[position];
    }
    return create ? insert_month(slice, month_day) : NULL;
}

static void step_month(recon_slice_t *slice, int32_t month_day, bool up) {
    recon_month_t *month = month_of(slice, month_day, up);
    if (month == NULL) return;
    if (up && month->unbalanced < UINT32_MAX) month->unbalanced++;
    if (!up && month->unbalanced > 0) month->unbalanced--;
}

void recon_mark(recon_slice_t *slice, uint32_t match, bool unbalanced) {
    const recon_match_t *record = recon_match(slice, match);
    uint32_t index;
    if (record == NULL) return;
    step_month(slice, record->month_day, unbalanced);
    for (index = record->first; index != 0; index = recon_member_after(slice, index)) {
        const recon_member_rec_t *member = &slice->members[index - 1u];
        step(unbalanced_slot(slice, member->kind, member->ref), unbalanced);
    }
}

void recon_declare(recon_slice_t *slice, uint32_t match, uint8_t field, uint8_t length) {
    bankbook_text_ref_t *ref = &slice->refs[match - 1u][field - 1u];
    if (length == 0 || ref->declared != 0) return;
    if (RECON_POOL_BYTES - recon_pool_used(slice) < length) {
        if (slice->n_refused < UINT32_MAX) slice->n_refused++;
        return;
    }
    ref->at = recon_pool_used(slice);
    ref->declared = length;
    slice->pool_used = recon_pool_used(slice) + length;
}

static void count_refused(recon_slice_t *slice) {
    if (slice->n_refused < UINT32_MAX) slice->n_refused++;
}

static bool part_applied(const bankbook_text_ref_t *ref, const textparts_part_t *part) {
    textparts_state_t state = recon_ref_state(ref);
    return textparts_complete(&state) || (part->part >= 1 && part->part < ref->next_part);
}

static void apply_part(recon_slice_t *slice, bankbook_text_ref_t *ref, const textparts_part_t *part) {
    textparts_state_t state = recon_ref_state(ref);
    if (ref->declared == 0 || ref->at > (uint32_t)RECON_POOL_BYTES - ref->declared) {
        count_refused(slice);
        return;
    }
    if (textparts_apply(&state, (char *)(slice->pool + ref->at), ref->declared, part) == TEXTPARTS_REFUSED) {
        count_refused(slice);
        return;
    }
    ref->received = (uint8_t)state.len;
    ref->next_part = state.next_part;
    ref->n_parts = state.n_parts;
}

void recon_fold_text(recon_slice_t *slice, const ev_t *event) {
    textparts_part_t part;
    bankbook_text_ref_t *ref;
    uint32_t match = 0;
    if (!ev_get(event, recon_row(RECON_TEXT_SET), &part, sizeof part)) return;
    if (!club_id_to_u32(part.owner, &match) || recon_match(slice, match) == NULL ||
        part.field < RECON_TEXT_NOTE || part.field > RECON_TEXT_DISSOLVE) {
        count_refused(slice);
        return;
    }
    ref = &slice->refs[match - 1u][part.field - 1u];
    if (part_applied(ref, &part)) return;
    apply_part(slice, ref, &part);
}
