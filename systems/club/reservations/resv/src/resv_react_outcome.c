#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static const char texts_incomplete[] = "texts incomplete";

static const ev_type_t *tick_row(void) {
    size_t i;
    for (i = 0; i < club_root_n_types; i++) {
        if (club_root_types[i].id == CLUB_TICK) return &club_root_types[i];
    }
    return NULL;
}

static const resv_change_t *change_of(const resv_slice_t *s, uint32_t change) {
    uint32_t at = resv_change_at(s, change);
    return at == RESV_NO_SLOT ? NULL : &s->change[at];
}

static resv_outcome_t outcome_of(const resv_change_t *ch) {
    resv_outcome_t o;
    memset(&o, 0, sizeof o);
    o.change = ch->request.change;
    o.kind = ch->request.kind;
    o.fields = ch->request.fields;
    o.texts = ch->request.texts;
    memcpy(o.resv, ch->request.resv, sizeof o.resv);
    return o;
}

static bool applies_to_mirror(const resv_slice_t *s, const resv_change_t *ch) {
    bool in_mirror = resv_record_at(s, ch->request.resv) != RESV_NO_SLOT;
    if (ch->request.kind == RESV_BOOK) return in_mirror || s->n_records < RESV_CAP;
    return in_mirror;
}

static uint8_t apply_problem(const resv_ctx_t *c, const resv_outcome_t *cmd, const resv_change_t *ch) {
    resv_outcome_t only_change;
    memset(&only_change, 0, sizeof only_change);
    only_change.change = cmd->change;
    if (memcmp(&only_change, cmd, sizeof only_change) != 0) return RESV_REJECT_BAD_FIELD;
    if (ch == NULL) return RESV_REJECT_UNKNOWN;
    if (ch->state == RESV_CHANGE_FAILED) return RESV_REJECT_NOT_WAITING;
    if (ch->state == RESV_CHANGE_WAITING && !resv_change_ready(c->core, c->texts, ch)) return RESV_REJECT_NOT_READY;
    return 0;
}

void resv_react_apply(const resv_ctx_t *c) {
    resv_outcome_t cmd, fact;
    const resv_change_t *ch;
    uint8_t problem;
    if (!ev_get(c->cmd, resv_row(RESV_APPLY), &cmd, sizeof cmd)) return;
    ch = change_of(c->core, cmd.change);
    problem = apply_problem(c, &cmd, ch);
    if (problem != 0) {
        resv_reject(c, ch == NULL ? NULL : ch->request.resv, cmd.change, problem, 0);
        return;
    }
    if (ch->state != RESV_CHANGE_WAITING) return;
    fact = outcome_of(ch);
    fact.applies = applies_to_mirror(c->core, ch) ? 1 : 0;
    resv_emit(c, RESV_APPLIED, &fact, sizeof fact);
}

static uint8_t fail_problem(const resv_outcome_t *cmd, const resv_change_t *ch) {
    if (cmd->kind != 0 || cmd->fields != 0 || cmd->texts != 0 || cmd->applies != 0) return RESV_REJECT_BAD_FIELD;
    if (!resv_all_zero(cmd->resv, sizeof cmd->resv)) return RESV_REJECT_BAD_FIELD;
    if (!resv_padded_text_ok(cmd->reason, sizeof cmd->reason)) return RESV_REJECT_BAD_TEXT;
    if (ch == NULL) return RESV_REJECT_UNKNOWN;
    if (ch->state == RESV_CHANGE_APPLIED) return RESV_REJECT_NOT_WAITING;
    return 0;
}

static void emit_failed(const resv_ctx_t *c, const resv_change_t *ch, const char *reason, size_t len) {
    resv_outcome_t fact = outcome_of(ch);
    memcpy(fact.reason, reason, len);
    resv_emit(c, RESV_FAILED, &fact, sizeof fact);
}

void resv_react_fail(const resv_ctx_t *c) {
    resv_outcome_t cmd;
    const resv_change_t *ch;
    uint8_t problem;
    if (!ev_get(c->cmd, resv_row(RESV_FAIL), &cmd, sizeof cmd)) return;
    ch = change_of(c->core, cmd.change);
    problem = fail_problem(&cmd, ch);
    if (problem != 0) {
        resv_reject(c, ch == NULL ? NULL : ch->request.resv, cmd.change, problem, 0);
        return;
    }
    if (ch->state == RESV_CHANGE_WAITING) emit_failed(c, ch, cmd.reason, sizeof cmd.reason);
}

static const resv_change_t *next_incomplete(const resv_ctx_t *c, uint32_t after) {
    const resv_change_t *best = NULL;
    uint32_t i;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *ch = &c->core->change[i];
        if (ch->state != RESV_CHANGE_WAITING || ch->request.change <= after) continue;
        if (best != NULL && ch->request.change >= best->request.change) continue;
        if (!resv_texts_complete(c->texts, ch)) best = ch;
    }
    return best;
}

void resv_tick_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    resv_ctx_t c;
    club_tick_t tick;
    uint32_t after = 0, n;
    if (slices == NULL || e == NULL || out == NULL || e->h.type != CLUB_TICK) return;
    if (!ev_get(e, tick_row(), &tick, sizeof tick)) return;
    c = (resv_ctx_t){slices[0], slices[1], NULL, e, out};
    if (c.core == NULL || c.texts == NULL) return;
    for (n = 0; n < RESV_TICK_FAILS; n++) {
        const resv_change_t *ch = next_incomplete(&c, after);
        if (ch == NULL) return;
        emit_failed(&c, ch, texts_incomplete, sizeof texts_incomplete - 1u);
        after = ch->request.change;
    }
}
