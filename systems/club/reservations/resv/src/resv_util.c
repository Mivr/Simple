#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static const uint16_t text_limits[RESV_TEXT_FIELDS] = {
    RESV_NAME_MAX, RESV_PHONE_MAX, RESV_EMAIL_MAX, RESV_NOTES_MAX, RESV_CANCEL_REASON_MAX,
};

static const uint8_t field_bits_of_texts[RESV_TEXT_FIELDS] = {
    RESV_F_GUEST, RESV_F_GUEST, RESV_F_GUEST, RESV_F_NOTES, RESV_F_STATUS,
};

const ev_type_t *resv_row(uint16_t type) {
    size_t i;
    for (i = 0; i < resv_n_types; i++) {
        if (resv_types[i].id == type) return &resv_types[i];
    }
    return NULL;
}

bool resv_all_zero(const void *bytes, size_t n) {
    const uint8_t *b = bytes;
    size_t i;
    for (i = 0; i < n; i++) {
        if (b[i] != 0) return false;
    }
    return true;
}

bool resv_same_id(const uint8_t a[RESV_ID_BYTES], const uint8_t b[RESV_ID_BYTES]) {
    return memcmp(a, b, RESV_ID_BYTES) == 0;
}

bool resv_padded_text_ok(const char *text, size_t cap) {
    size_t len = 0;
    while (len < cap && text[len] != '\0') len++;
    if (len == 0 || !resv_all_zero(text + len, cap - len)) return false;
    return textparts_count((core_str_t){text, len}) == 1;
}

bool resv_lang_letters(const char lang[2]) {
    return lang[0] >= 'a' && lang[0] <= 'z' && lang[1] >= 'a' && lang[1] <= 'z';
}

uint32_t resv_record_at(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]) {
    uint32_t i;
    for (i = 0; i < RESV_CAP; i++) {
        if ((s->rec[i].flags & RESV_REC_USED) != 0 && resv_same_id(s->rec[i].core.id, id)) return i;
    }
    return RESV_NO_SLOT;
}

uint32_t resv_free_record_at(const resv_slice_t *s) {
    uint32_t i;
    for (i = 0; i < RESV_CAP; i++) {
        if ((s->rec[i].flags & RESV_REC_USED) == 0) return i;
    }
    return RESV_NO_SLOT;
}

uint32_t resv_change_at(const resv_slice_t *s, uint32_t change) {
    uint32_t i;
    if (change == 0) return RESV_NO_SLOT;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        if (s->change[i].state != RESV_CHANGE_FREE && s->change[i].request.change == change) return i;
    }
    return RESV_NO_SLOT;
}

uint32_t resv_free_change_at(const resv_slice_t *s) {
    uint32_t i;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        if (s->change[i].state == RESV_CHANGE_FREE) return i;
    }
    return RESV_NO_SLOT;
}

void resv_change_owner(uint8_t owner[RESV_ID_BYTES], uint32_t change) {
    club_id_from_u32(owner, change);
}

uint8_t resv_text_bit(uint8_t field) {
    if (field < RESV_TEXT_NAME || field > RESV_TEXT_REASON) return 0;
    return (uint8_t)(1u << (field - 1u));
}

uint8_t resv_field_bit_of_text(uint8_t field) {
    if (resv_text_bit(field) == 0) return 0;
    return field_bits_of_texts[field - 1u];
}

uint8_t resv_field_bits_of_texts(uint8_t texts) {
    uint8_t fields = 0, field;
    for (field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        if ((texts & resv_text_bit(field)) != 0) fields |= resv_field_bit_of_text(field);
    }
    return fields;
}

size_t resv_text_max(uint8_t field) {
    if (resv_text_bit(field) == 0) return 0;
    return text_limits[field - 1u];
}

void resv_emit(const resv_ctx_t *c, uint16_t type, const void *payload, size_t n) {
    ev_t fact;
    rx_emit_t *out = c->out;
    if (!ev_put(&fact, resv_row(type), payload, n)) return;
    fact.h.corr = c->cmd->h.corr;
    fact.h.mono_ms = c->cmd->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void resv_reject(const resv_ctx_t *c, const uint8_t id[RESV_ID_BYTES], uint32_t change, uint8_t reason,
                 uint8_t field) {
    resv_rejected_t r;
    memset(&r, 0, sizeof r);
    if (id != NULL) memcpy(r.id, id, sizeof r.id);
    r.change = change;
    r.command = c->cmd->h.type;
    r.reason = reason;
    r.field = field;
    resv_emit(c, RESV_REJECTED, &r, sizeof r);
}
