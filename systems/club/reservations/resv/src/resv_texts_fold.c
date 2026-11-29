#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static void count_refused(resv_texts_t *t) {
    if (t->n_refused < UINT32_MAX) t->n_refused++;
}

static void refuse_part(resv_texts_t *t) {
    count_refused(t);
    memset(&t->stage, 0, sizeof t->stage);
}

static void open_stage(resv_texts_t *t, const textparts_part_t *p, uint8_t kind, size_t base) {
    core_str_t stored = resv_blob_text(t, p->owner, kind, p->field);
    memset(&t->stage, 0, sizeof t->stage);
    memcpy(t->stage.owner, p->owner, sizeof t->stage.owner);
    t->stage.kind = kind;
    t->stage.field = p->field;
    if (base == 0) return;
    memcpy(t->stage.text, stored.ptr, base);
    t->stage.state = (textparts_state_t){(uint16_t)base, p->part, p->n_parts};
}

static void commit_stage(resv_texts_t *t) {
    core_str_t text = textparts_text(&t->stage.state, t->stage.text);
    if (!resv_blob_write(t, t->stage.owner, t->stage.kind, t->stage.field, text)) count_refused(t);
    memset(&t->stage, 0, sizeof t->stage);
}

static void fold_part(resv_texts_t *t, const ev_t *e, uint16_t type, uint8_t kind) {
    textparts_part_t p;
    textparts_rc_t rc;
    size_t base;
    uint8_t mode;
    if (!ev_get(e, resv_row(type), &p, sizeof p)) return;
    if (!textparts_part_ok(&p) || resv_text_bit(p.field) == 0) {
        refuse_part(t);
        return;
    }
    mode = resv_text_mode(t, &p, kind, kind == RESV_OWNER_RECORD, &base);
    if (mode == RESV_MODE_NONE) {
        refuse_part(t);
        return;
    }
    if (mode != RESV_MODE_CONTINUE) open_stage(t, &p, kind, base);
    rc = textparts_apply(&t->stage.state, t->stage.text, resv_text_max(p.field), &p);
    if (rc == TEXTPARTS_REFUSED) refuse_part(t);
    if (rc == TEXTPARTS_COMPLETE) commit_stage(t);
}

static void clear_text(resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t field) {
    if (!resv_blob_write(t, owner, RESV_OWNER_RECORD, field, (core_str_t){NULL, 0})) count_refused(t);
}

static void fold_set(resv_texts_t *t, const ev_t *e) {
    resv_core_t c;
    uint8_t field;
    if (!ev_get(e, resv_row(RESV_SET), &c, sizeof c)) return;
    for (field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        if ((c.texts & resv_text_bit(field)) == 0) clear_text(t, c.id, field);
    }
}

static void fold_removed(resv_texts_t *t, const ev_t *e) {
    resv_id_t r;
    if (ev_get(e, resv_row(RESV_REMOVED), &r, sizeof r)) resv_blob_remove(t, r.id, RESV_OWNER_RECORD);
}

static uint8_t covered_texts(uint8_t fields) {
    uint8_t texts = 0, field;
    for (field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        if ((fields & resv_field_bit_of_text(field)) != 0) texts |= resv_text_bit(field);
    }
    return texts;
}

static void fold_applied(resv_texts_t *t, const ev_t *e) {
    resv_outcome_t o;
    uint8_t owner[RESV_ID_BYTES];
    if (!ev_get(e, resv_row(RESV_APPLIED), &o, sizeof o)) return;
    resv_change_owner(owner, o.change);
    if (o.applies == 0) {
        resv_blob_remove(t, owner, RESV_OWNER_CHANGE);
        return;
    }
    if (o.texts != 0 && resv_blob_at(t, owner, RESV_OWNER_CHANGE) == RESV_NO_SLOT) return;
    resv_blob_take_change(t, owner, o.resv, covered_texts(o.fields));
}

static void fold_forgotten(resv_texts_t *t, const ev_t *e) {
    resv_change_id_t f;
    uint8_t owner[RESV_ID_BYTES];
    if (!ev_get(e, resv_row(RESV_CHANGE_FORGOTTEN), &f, sizeof f)) return;
    resv_change_owner(owner, f.change);
    resv_blob_remove(t, owner, RESV_OWNER_CHANGE);
}

void resv_texts_fold(void *slice, const ev_t *e) {
    resv_texts_t *t = slice;
    if (t == NULL || e == NULL) return;
    switch (e->h.type) {
    case RESV_SET: fold_set(t, e); break;
    case RESV_TEXT_SET: fold_part(t, e, RESV_TEXT_SET, RESV_OWNER_RECORD); break;
    case RESV_REQUEST_TEXT_SET: fold_part(t, e, RESV_REQUEST_TEXT_SET, RESV_OWNER_CHANGE); break;
    case RESV_REMOVED: fold_removed(t, e); break;
    case RESV_APPLIED: fold_applied(t, e); break;
    case RESV_CHANGE_FORGOTTEN: fold_forgotten(t, e); break;
    default: break;
    }
}
