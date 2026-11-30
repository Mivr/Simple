#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static void count_refused(invoices_texts_t *texts) {
    if (texts->n_refused < UINT32_MAX) texts->n_refused++;
}

static invoices_text_ref_t *slot_ref(invoices_texts_t *texts, uint32_t invoice, uint8_t slot) {
    if (invoice == 0 || invoice > INVOICES_CAP || slot >= INVOICES_TEXT_REFS) return NULL;
    return &texts->refs[invoice - 1u][slot];
}

static void declare(invoices_texts_t *texts, uint32_t invoice, uint8_t slot, uint8_t len) {
    invoices_text_ref_t *ref = slot_ref(texts, invoice, slot);
    if (ref == NULL) return;
    if (len != 0 && ref->declared == len && ref->received == 0 && ref->next_part == 0) return;
    memset(ref, 0, sizeof *ref);
    if (len == 0) return;
    if (invoices_pool_free(texts) < len) {
        count_refused(texts);
        return;
    }
    ref->at = texts->used;
    ref->declared = len;
    texts->used += len;
}

static void declare_file(invoices_texts_t *texts, const ev_t *event) {
    invoices_file_t file;
    if (!ev_get(event, invoices_row(INVOICES_FILE_ADDED), &file, sizeof file)) return;
    declare(texts, file.invoice, INVOICES_SLOT_PATH, file.path_len);
    declare(texts, file.invoice, INVOICES_SLOT_DRIVE_ID, file.drive_id_len);
}

static void declare_reading(invoices_texts_t *texts, const ev_t *event) {
    invoices_reading_t reading;
    if (!ev_get(event, invoices_row(INVOICES_READING_SET), &reading, sizeof reading)) return;
    declare(texts, reading.invoice, INVOICES_SLOT_SUPPLIER, reading.supplier_len);
    declare(texts, reading.invoice, INVOICES_SLOT_NUMBER, reading.number_len);
    declare(texts, reading.invoice, INVOICES_SLOT_VAT_NO, reading.vat_no_len);
    declare(texts, reading.invoice, INVOICES_SLOT_READER_NOTE, reading.note_len);
}

static void declare_if_corrected(invoices_texts_t *texts, const invoices_reading_t *correction, uint8_t field,
                                 uint8_t len) {
    if ((correction->fields & invoices_bit(field)) != 0) {
        declare(texts, correction->invoice, invoices_slot(field), len);
    }
}

static void declare_corrected(invoices_texts_t *texts, const ev_t *event) {
    invoices_reading_t correction;
    if (!ev_get(event, invoices_row(INVOICES_CORRECTED), &correction, sizeof correction)) return;
    declare_if_corrected(texts, &correction, INVOICES_FIELD_SUPPLIER, correction.supplier_len);
    declare_if_corrected(texts, &correction, INVOICES_FIELD_NUMBER, correction.number_len);
    declare_if_corrected(texts, &correction, INVOICES_FIELD_VAT_NO, correction.vat_no_len);
}

static void declare_marked(invoices_texts_t *texts, const ev_t *event) {
    invoices_mark_t mark;
    if (!ev_get(event, invoices_row(INVOICES_MARKED), &mark, sizeof mark)) return;
    declare(texts, mark.invoice, INVOICES_SLOT_PERSON_NOTE, mark.note_len);
}

static void declare_payment(invoices_texts_t *texts, const ev_t *event) {
    invoices_payment_t payment;
    if (!ev_get(event, invoices_row(INVOICES_PAYMENT_SET), &payment, sizeof payment)) return;
    if (payment.paid_by != INVOICES_PAID_ELSEWHERE) return;
    declare(texts, payment.invoice, INVOICES_SLOT_PERSON_NOTE, payment.note_len);
}

static bool part_applied(const invoices_text_ref_t *ref, const textparts_part_t *part) {
    textparts_state_t state = invoices_ref_state(ref);
    return textparts_complete(&state) || (part->part >= 1 && part->part < ref->next_part);
}

static void apply_part(invoices_texts_t *texts, invoices_text_ref_t *ref, const textparts_part_t *part) {
    textparts_state_t state = invoices_ref_state(ref);
    if (ref->at > INVOICES_TEXT_POOL - (uint32_t)ref->declared) {
        count_refused(texts);
        return;
    }
    if (textparts_apply(&state, (char *)(texts->pool + ref->at), ref->declared, part) == TEXTPARTS_REFUSED) {
        count_refused(texts);
        return;
    }
    ref->received = (uint8_t)state.len;
    ref->next_part = state.next_part;
    ref->n_parts = state.n_parts;
}

static void fold_part(invoices_texts_t *texts, const ev_t *event) {
    textparts_part_t part;
    invoices_text_ref_t *ref;
    uint32_t invoice = 0;
    uint8_t slot;
    if (!ev_get(event, invoices_row(INVOICES_TEXT_SET), &part, sizeof part)) return;
    slot = invoices_slot(part.field);
    if (slot == INVOICES_NO_SLOT || !club_id_to_u32(part.owner, &invoice)) return;
    ref = slot_ref(texts, invoice, slot);
    if (ref == NULL || part_applied(ref, &part)) return;
    apply_part(texts, ref, &part);
}

void invoices_texts_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case INVOICES_FILE_ADDED: declare_file(slice, event); break;
    case INVOICES_READING_SET: declare_reading(slice, event); break;
    case INVOICES_CORRECTED: declare_corrected(slice, event); break;
    case INVOICES_TEXT_SET: fold_part(slice, event); break;
    case INVOICES_MARKED: declare_marked(slice, event); break;
    case INVOICES_PAYMENT_SET: declare_payment(slice, event); break;
    default: break;
    }
}
