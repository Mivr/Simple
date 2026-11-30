#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static bool one_part_field(uint8_t field) {
    return field == INVOICES_FIELD_EIK || field == INVOICES_FIELD_VAT_NO || field == INVOICES_FIELD_IBAN ||
           field == INVOICES_FIELD_BIC;
}

static bool text_field(uint8_t field) {
    return (field >= INVOICES_FIELD_SUPPLIER && field <= INVOICES_FIELD_NUMBER) ||
           (field >= INVOICES_FIELD_PATH && field <= INVOICES_FIELD_PERSON_NOTE);
}

static bool part_fields_ok(const textparts_part_t *part, uint32_t invoice) {
    if (!textparts_part_ok(part) || !text_field(part->field) || invoice == 0) return false;
    if (!invoices_printable(part->text, part->len)) return false;
    if (part->field == INVOICES_FIELD_DRIVE_ID && !invoices_drive_id_ok(part->text, part->len)) return false;
    if (!one_part_field(part->field)) return true;
    return part->part == 0 && part->n_parts == 1 && invoices_code_format_ok(part->field, part->text, part->len);
}

static uint8_t code_standing(const invoices_view_t *view, const invoices_record_t *record,
                             const textparts_part_t *part) {
    core_str_t given = {part->text, part->len};
    if ((record->pending & invoices_bit(part->field)) == 0) {
        return core_str_eq(invoices_stored_code(view->slice, record, part->field), given) ? INVOICES_NOTHING
                                                                                 : INVOICES_REJECT_TEXT_ORDER;
    }
    if (part->field == INVOICES_FIELD_IBAN && invoices_iban_find(view->slice, part->text, part->len) == 0 &&
        view->slice->n_ibans >= INVOICES_IBANS_CAP) {
        return INVOICES_REJECT_IBANS_FULL;
    }
    return INVOICES_VALID;
}

static bool same_part_of_stored(const invoices_texts_t *texts, const invoices_text_ref_t *ref,
                                const textparts_part_t *part) {
    textparts_part_t made;
    core_str_t stored = {(const char *)(texts->pool + ref->at), ref->received};
    if (!textparts_make(stored, part->part, &made)) return false;
    memcpy(made.owner, part->owner, sizeof made.owner);
    made.field = part->field;
    return memcmp(&made, part, sizeof made) == 0;
}

static bool applies_whole(const invoices_text_ref_t *ref, const textparts_part_t *part) {
    char scratch[INVOICES_PATH_MAX];
    textparts_state_t state = invoices_ref_state(ref);
    if (textparts_apply(&state, scratch, ref->declared, part) == TEXTPARTS_REFUSED) return false;
    return (unsigned)part->part + 1u < (unsigned)part->n_parts || state.len == ref->declared;
}

static uint8_t slot_standing(const invoices_texts_t *texts, uint32_t invoice, const textparts_part_t *part) {
    const invoices_text_ref_t *ref = invoices_ref(texts, invoice, part->field);
    textparts_state_t state;
    if (ref == NULL || ref->declared == 0) return INVOICES_REJECT_TEXT_ORDER;
    state = invoices_ref_state(ref);
    if (textparts_complete(&state)) {
        return same_part_of_stored(texts, ref, part) ? INVOICES_NOTHING : INVOICES_REJECT_TEXT_DONE;
    }
    return applies_whole(ref, part) ? INVOICES_VALID : INVOICES_REJECT_TEXT_ORDER;
}

static uint8_t text_problem(const invoices_view_t *view, const textparts_part_t *part, uint32_t invoice) {
    const invoices_record_t *record;
    if (!part_fields_ok(part, invoice)) return INVOICES_REJECT_BAD_FIELD;
    record = invoices_record(view->slice, invoice);
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if ((invoices_bit(part->field) & INVOICES_MASK_CODES) != 0) return code_standing(view, record, part);
    return slot_standing(view->texts, invoice, part);
}

void invoices_react_text(const invoices_view_t *view, const ev_t *command, rx_emit_t *out) {
    textparts_part_t part;
    invoices_rejected_t rejected;
    uint32_t invoice = 0;
    uint8_t problem;
    if (!ev_get(command, invoices_row(INVOICES_PUT_TEXT), &part, sizeof part)) return;
    if (!club_id_to_u32(part.owner, &invoice)) invoice = 0;
    problem = text_problem(view, &part, invoice);
    if (problem == INVOICES_NOTHING) return;
    if (problem == INVOICES_VALID) {
        invoices_emit(out, command, INVOICES_TEXT_SET, &part, sizeof part);
        return;
    }
    memset(&rejected, 0, sizeof rejected);
    rejected.invoice = invoice;
    rejected.reason = problem;
    rejected.field = part.field;
    invoices_refuse(out, command, &rejected);
}
