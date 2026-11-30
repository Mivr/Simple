#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static const uint8_t slot_of_field[INVOICES_FIELDS_ALL + 1] = {
    INVOICES_NO_SLOT,          INVOICES_SLOT_SUPPLIER,  INVOICES_NO_SLOT,         INVOICES_SLOT_VAT_NO,
    INVOICES_NO_SLOT,          INVOICES_NO_SLOT,        INVOICES_SLOT_NUMBER,     INVOICES_NO_SLOT,
    INVOICES_NO_SLOT,          INVOICES_NO_SLOT,        INVOICES_NO_SLOT,         INVOICES_NO_SLOT,
    INVOICES_NO_SLOT,          INVOICES_NO_SLOT,        INVOICES_NO_SLOT,         INVOICES_NO_SLOT,
    INVOICES_NO_SLOT,          INVOICES_SLOT_PATH,      INVOICES_SLOT_DRIVE_ID,   INVOICES_SLOT_READER_NOTE,
    INVOICES_SLOT_PERSON_NOTE,
};

const ev_type_t *invoices_row(uint16_t type_id) {
    size_t row;
    for (row = 0; row < invoices_n_types; row++) {
        if (invoices_types[row].id == type_id) return &invoices_types[row];
    }
    return NULL;
}

bool invoices_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t position;
    for (position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

size_t invoices_bounded_len(const char *text, size_t cap) {
    size_t len = 0;
    while (len < cap && text[len] != 0) len++;
    return len;
}

uint32_t invoices_used(const invoices_slice_t *slice) {
    return slice->n_records < INVOICES_CAP ? slice->n_records : INVOICES_CAP;
}

uint16_t invoices_bit(uint8_t field) {
    if (field == 0 || field > INVOICES_FIELDS) return 0;
    return (uint16_t)(1u << (field - 1u));
}

bool invoices_day_ok(int32_t day) {
    return day == 0 || (day >= INVOICES_DAY_MIN && day <= INVOICES_DAY_MAX);
}

bool invoices_amount_ok(int32_t cents) {
    return cents >= -INVOICES_AMOUNT_MAX_CENTS && cents <= INVOICES_AMOUNT_MAX_CENTS;
}

static uint8_t payreq_lookup(const void *ctx, uint32_t request) {
    return (uint8_t)payreq_status(ctx, request, NULL);
}

bool invoices_view_bind(invoices_view_t *view, const void *const *slices) {
    size_t position;
    memset(view, 0, sizeof *view);
    for (position = 0; position < INVOICES_READ_SLICES; position++) {
        if (slices[position] == NULL) return false;
    }
    view->slice = slices[0];
    view->texts = slices[1];
    view->ledger = slices[2];
    view->notify = slices[3];
    view->requests.ctx = slices[4];
    view->requests.status = payreq_lookup;
    return true;
}

uint8_t invoices_slot(uint8_t field) {
    return field <= INVOICES_FIELDS_ALL ? slot_of_field[field] : INVOICES_NO_SLOT;
}

uint32_t invoices_pool_free(const invoices_texts_t *texts) {
    return texts->used < INVOICES_TEXT_POOL ? INVOICES_TEXT_POOL - texts->used : 0;
}

const invoices_text_ref_t *invoices_ref(const invoices_texts_t *texts, uint32_t invoice, uint8_t field) {
    uint8_t slot = invoices_slot(field);
    if (texts == NULL || invoice == 0 || invoice > INVOICES_CAP || slot == INVOICES_NO_SLOT) return NULL;
    return &texts->refs[invoice - 1u][slot];
}

textparts_state_t invoices_ref_state(const invoices_text_ref_t *ref) {
    textparts_state_t state;
    state.len = ref->received;
    state.next_part = ref->next_part;
    state.n_parts = ref->n_parts;
    return state;
}

bool invoices_ref_complete(const invoices_text_ref_t *ref) {
    textparts_state_t state = invoices_ref_state(ref);
    return ref->declared != 0 && textparts_complete(&state) && ref->received == ref->declared;
}

uint16_t invoices_iban_find(const invoices_slice_t *slice, const char *text, size_t len) {
    uint32_t entry;
    uint32_t held = slice->n_ibans < INVOICES_IBANS_CAP ? slice->n_ibans : INVOICES_IBANS_CAP;
    for (entry = 0; entry < held; entry++) {
        const invoices_iban_t *iban = &slice->ibans[entry];
        if (iban->len == len && memcmp(iban->iban, text, len) == 0) return (uint16_t)(entry + 1u);
    }
    return 0;
}

uint8_t invoices_request_status(const invoices_requests_t *requests, uint32_t request) {
    if (requests == NULL || requests->status == NULL) return INVOICES_REQUEST_UNKNOWN;
    return requests->status(requests->ctx, request);
}

bool invoices_entry_live(const ledger_slice_t *ledger, uint32_t entry) {
    const ledger_record_t *record = ledger == NULL ? NULL : ledger_entry(ledger, entry);
    return record != NULL && (record->flags & LEDGER_FLAG_VOIDED) == 0;
}

bool invoices_request_active(const invoices_record_t *record, const invoices_requests_t *requests) {
    uint8_t status;
    if (record->paid_by != INVOICES_PAID_BY_REQUEST) return false;
    status = invoices_request_status(requests, record->paid_ref);
    return status == INVOICES_REQUEST_REQUESTED || status == INVOICES_REQUEST_PAID;
}

bool invoices_link_live(const invoices_record_t *record, const ledger_slice_t *ledger,
                        const invoices_requests_t *requests) {
    switch (record->paid_by) {
    case INVOICES_PAID_BY_REQUEST: return invoices_request_active(record, requests);
    case INVOICES_PAID_BY_LEDGER: return invoices_entry_live(ledger, record->paid_ref);
    case INVOICES_PAID_ELSEWHERE: return true;
    default: return false;
    }
}

void invoices_append(rx_emit_t *out, const ev_t *input, ev_t *event) {
    event->h.corr = input->h.corr;
    event->h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = *event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void invoices_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, invoices_row(type), payload, bytes)) return;
    invoices_append(out, input, &fact);
}

void invoices_refuse(rx_emit_t *out, const ev_t *command, const invoices_rejected_t *rejected) {
    invoices_rejected_t made = *rejected;
    made.command = command->h.type;
    made.reserved = 0;
    invoices_emit(out, command, INVOICES_REJECTED, &made, sizeof made);
}

void invoices_refuse_invoice(rx_emit_t *out, const ev_t *command, uint32_t invoice, uint8_t reason) {
    invoices_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.invoice = invoice;
    rejected.reason = reason;
    invoices_refuse(out, command, &rejected);
}
