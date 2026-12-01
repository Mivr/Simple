#include <string.h>

#include "systems/club/books/recon/src/recon_internal.h"

const ev_type_t *recon_row(uint16_t type_id) {
    size_t row;
    for (row = 0; row < recon_n_types; row++) {
        if (recon_types[row].id == type_id) return &recon_types[row];
    }
    return NULL;
}

bool recon_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t position;
    for (position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

bool recon_day_ok(int32_t day) {
    return day >= BANKBOOK_DAY_MIN && day <= BANKBOOK_DAY_MAX;
}

bool recon_is_money(uint8_t kind) {
    return kind == RECON_LINE || kind == RECON_CASH;
}

bool recon_is_subject(uint8_t kind) {
    return kind >= RECON_LINE && kind <= RECON_REQUEST;
}

uint32_t recon_subject_cap(uint8_t kind) {
    switch (kind) {
    case RECON_LINE: return BANKBOOK_LINES_CAP;
    case RECON_CASH: return LEDGER_ENTRIES_CAP;
    case RECON_INVOICE: return INVOICES_CAP;
    case RECON_REQUEST: return PAYREQ_CAP;
    default: return 0;
    }
}

static uint32_t clamp(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t recon_matches_used(const recon_slice_t *slice) {
    return clamp(slice->n_matches, RECON_MATCHES_CAP);
}

uint32_t recon_members_used(const recon_slice_t *slice) {
    return clamp(slice->n_members, RECON_MEMBERS_CAP);
}

uint32_t recon_pool_used(const recon_slice_t *slice) {
    return clamp(slice->pool_used, RECON_POOL_BYTES);
}

uint32_t recon_months_used(const recon_slice_t *slice) {
    return clamp(slice->n_months, RECON_MONTHS_CAP);
}

bool recon_live(const recon_match_t *match) {
    return match != NULL && (match->flags & RECON_MATCH_DISSOLVED) == 0;
}

uint32_t recon_member_after(const recon_slice_t *slice, uint32_t index) {
    uint32_t next;
    if (index == 0 || index > recon_members_used(slice)) return 0;
    next = slice->members[index - 1u].next;
    return next > index && next <= recon_members_used(slice) ? next : 0;
}

bool recon_same_subject(const recon_member_rec_t *held, const recon_member_t *member) {
    if (held->kind != member->kind) return false;
    if (member->kind != RECON_REASON) return held->ref == member->ref;
    return held->reason == member->reason && held->night == member->night && held->payee == member->payee;
}

bool recon_holds(const recon_slice_t *slice, uint32_t match, const recon_member_t *member) {
    const recon_match_t *record = recon_match(slice, match);
    uint32_t index;
    if (record == NULL) return false;
    for (index = record->first; index != 0; index = recon_member_after(slice, index)) {
        if (index > recon_members_used(slice)) return false;
        if (recon_same_subject(&slice->members[index - 1u], member)) return true;
    }
    return false;
}

textparts_state_t recon_ref_state(const bankbook_text_ref_t *ref) {
    textparts_state_t state;
    state.len = ref->received;
    state.next_part = ref->next_part;
    state.n_parts = ref->n_parts;
    return state;
}

bool recon_ref_complete(const bankbook_text_ref_t *ref) {
    textparts_state_t state = recon_ref_state(ref);
    return ref->declared != 0 && textparts_complete(&state) && ref->received == ref->declared;
}

int64_t recon_allocated_of(const recon_slice_t *slice, uint8_t kind, uint32_t ref) {
    if (slice == NULL || ref == 0 || ref > recon_subject_cap(kind)) return 0;
    switch (kind) {
    case RECON_LINE: return slice->line_allocated[ref - 1u];
    case RECON_CASH: return slice->cash_allocated[ref - 1u];
    case RECON_INVOICE: return slice->invoice_allocated[ref - 1u];
    default: return slice->request_allocated[ref - 1u];
    }
}

const recon_month_t *recon_month_row(const recon_slice_t *slice, int32_t month_day) {
    uint32_t used = recon_months_used(slice), position;
    for (position = 0; position < used; position++) {
        if (slice->months[position].month_day == month_day) return &slice->months[position];
    }
    return NULL;
}

static void append(rx_emit_t *out, const ev_t *input, ev_t *event) {
    event->h.corr = input->h.corr;
    event->h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = *event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void recon_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, recon_row(type), payload, bytes)) return;
    append(out, input, &fact);
}

void recon_refuse(rx_emit_t *out, const ev_t *command, const recon_rejected_t *rejected) {
    recon_rejected_t fact = *rejected;
    fact.command = command->h.type;
    fact.reserved = 0;
    recon_emit(out, command, RECON_REJECTED, &fact, sizeof fact);
}
