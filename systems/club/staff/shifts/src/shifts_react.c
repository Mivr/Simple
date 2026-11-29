#include <string.h>

#include "systems/club/staff/shifts/src/shifts_command.h"

void shifts_emit(rx_emit_t *out, const ev_t *cmd, uint16_t type, const void *payload, size_t n) {
    ev_t *slot;
    if (out->n >= out->cap) {
        out->n = (uint8_t)(out->cap + 1u);
        return;
    }
    slot = &out->ev[out->n];
    if (!ev_put(slot, shifts_row_of(type), payload, n)) return;
    slot->h.corr = cmd->h.corr;
    slot->h.mono_ms = cmd->h.mono_ms;
    out->n++;
}

void shifts_answer(const shifts_cmd_t *c, uint16_t type, const void *payload, size_t n) {
    shifts_emit(c->out, c->cmd, type, payload, n);
}

void shifts_refuse(const shifts_cmd_t *c, const uint8_t id[CLUB_ID_BYTES], const shifts_problem_t *p) {
    shifts_rejected_t r;
    memset(&r, 0, sizeof r);
    memcpy(r.id, id, CLUB_ID_BYTES);
    r.command = c->cmd->h.type;
    r.reason = p->reason;
    r.position = p->position;
    r.slot = p->slot;
    r.person = p->person;
    shifts_answer(c, SHIFTS_REJECTED, &r, sizeof r);
}

bool shifts_offset_ok(int16_t offset) {
    return offset >= -SHIFTS_OFFSET_MAX_MIN && offset <= SHIFTS_OFFSET_MAX_MIN;
}

bool shifts_pay_ok(int32_t pay_cents) {
    return pay_cents == SHIFTS_NO_PAY || (pay_cents >= 0 && pay_cents <= SHIFTS_PAY_MAX_CENTS);
}

static uint8_t lowest_free_position(const shifts_slice_t *s) {
    uint8_t id;
    for (id = 1; id <= SHIFTS_POSITIONS_CAP; id++) {
        if (shifts_position(s, id) == NULL) return id;
    }
    return 0;
}

static bool name_taken(const shifts_slice_t *s, const shifts_position_t *p) {
    uint8_t other = shifts_position_by_name(s, (core_str_t){p->name, shifts_text_len(p->name, sizeof p->name)});
    return other != 0 && other != p->id;
}

static uint8_t position_problem(const shifts_slice_t *s, const shifts_position_t *p) {
    if (!shifts_all_zero(p->reserved, sizeof p->reserved)) return SHIFTS_REJECT_MALFORMED;
    if (p->id > SHIFTS_POSITIONS_CAP || (p->id != 0 && shifts_position(s, p->id) == NULL))
        return SHIFTS_REJECT_NO_POSITION;
    if (!shifts_name_ok(p->name, sizeof p->name)) return SHIFTS_REJECT_BAD_TEXT;
    if (!shifts_pay_ok(p->pay_cents)) return SHIFTS_REJECT_BAD_PAY;
    if (name_taken(s, p)) return SHIFTS_REJECT_NAME_TAKEN;
    if (p->id == 0 && lowest_free_position(s) == 0) return SHIFTS_REJECT_FULL_POSITIONS;
    return 0;
}

static void react_position(const shifts_cmd_t *c) {
    shifts_position_t p;
    shifts_problem_t problem = {0, 0, 0, 0};
    uint8_t id[CLUB_ID_BYTES] = {0};
    if (!ev_get(c->cmd, shifts_row_of(SHIFTS_PUT_POSITION), &p, sizeof p)) return;
    problem.reason = position_problem(c->s, &p);
    if (problem.reason != 0) {
        id[0] = p.id;
        shifts_refuse(c, id, &problem);
        return;
    }
    if (p.id == 0) {
        p.id = lowest_free_position(c->s);
    } else if (memcmp(&c->s->position[p.id - 1u], &p, sizeof p) == 0) {
        return;
    }
    shifts_answer(c, SHIFTS_POSITION_SET, &p, sizeof p);
}

static bool stage_malformed(const shifts_stage_t *st) {
    if (st->reserved != 0 || !shifts_all_zero(st->reserved2, sizeof st->reserved2)) return true;
    if (st->n == 0 || st->n > SHIFTS_STAGE_LINES || st->total == 0 || st->total > SHIFTS_LINES_CAP) return true;
    if (st->first + st->n > st->total) return true;
    return !shifts_all_zero(&st->line[st->n], sizeof st->line[0] * (size_t)(SHIFTS_STAGE_LINES - st->n));
}

static shifts_problem_t stage_problem(const shifts_slice_t *s, const shifts_stage_t *st) {
    shifts_problem_t p = {0, 0, 0, 0};
    unsigned i;
    if (stage_malformed(st)) p.reason = SHIFTS_REJECT_MALFORMED;
    for (i = 0; p.reason == 0 && i < st->n; i++) {
        if (shifts_position(s, st->line[i].position) != NULL) continue;
        p.reason = SHIFTS_REJECT_NO_POSITION;
        p.position = st->line[i].position;
    }
    for (i = 0; p.reason == 0 && i < st->n; i++) {
        if (st->line[i].count == 0 || st->line[i].count > SHIFTS_DEFAULT_SHIFTS_CAP) p.reason = SHIFTS_REJECT_BAD_DEFAULTS;
    }
    for (i = 0; p.reason == 0 && i < st->n; i++) {
        if (!shifts_offset_ok(st->line[i].start_offset) || !shifts_offset_ok(st->line[i].end_offset))
            p.reason = SHIFTS_REJECT_BAD_TIME;
    }
    return p;
}

static void react_stage(const shifts_cmd_t *c) {
    shifts_stage_t st;
    shifts_staging_t after;
    shifts_problem_t p;
    if (!ev_get(c->cmd, shifts_row_of(SHIFTS_STAGE_DEFAULTS), &st, sizeof st)) return;
    p = stage_problem(c->s, &st);
    if (p.reason != 0) {
        shifts_refuse(c, st.series, &p);
        return;
    }
    after = c->s->staging;
    shifts_stage_into(&after, &st);
    if (memcmp(&after, &c->s->staging, sizeof after) == 0) return;
    shifts_answer(c, SHIFTS_DEFAULTS_STAGED, &st, sizeof st);
}

static uint8_t commit_problem(const shifts_cmd_t *c, const shifts_commit_t *k) {
    const shifts_staging_t *g = &c->s->staging;
    if (!shifts_staging_matches(g, k) || shifts_staged_heads(g, k->total) > SHIFTS_DEFAULT_SHIFTS_CAP)
        return SHIFTS_REJECT_BAD_DEFAULTS;
    if (cal_series(c->cal, k->series) == NULL) return SHIFTS_REJECT_NO_SERIES;
    if (shifts_series_at(c->s, k->series) == SHIFTS_NOT_FOUND && shifts_free_series(c->s) == SHIFTS_NOT_FOUND)
        return SHIFTS_REJECT_FULL_SERIES;
    return 0;
}

static bool commit_changes(const shifts_slice_t *s, const shifts_commit_t *k) {
    const shifts_series_t *x = shifts_defaults(s, k->series);
    if (k->total == 0) return x != NULL;
    if (x == NULL || x->n_lines != k->total) return true;
    return memcmp(x->line, s->staging.line, sizeof x->line[0] * k->total) != 0;
}

static void react_commit(const shifts_cmd_t *c) {
    shifts_commit_t k;
    shifts_problem_t p = {0, 0, 0, 0};
    if (!ev_get(c->cmd, shifts_row_of(SHIFTS_COMMIT_DEFAULTS), &k, sizeof k)) return;
    if (!shifts_all_zero(k.reserved, sizeof k.reserved) || k.total > SHIFTS_LINES_CAP) {
        p.reason = SHIFTS_REJECT_MALFORMED;
    } else if (k.total != 0) {
        p.reason = commit_problem(c, &k);
    }
    if (p.reason != 0) {
        shifts_refuse(c, k.series, &p);
        return;
    }
    if (commit_changes(c->s, &k)) shifts_answer(c, SHIFTS_DEFAULTS_SET, &k, sizeof k);
}

static void dispatch(const shifts_cmd_t *c) {
    switch (c->cmd->h.type) {
    case SHIFTS_PUT_POSITION: react_position(c); break;
    case SHIFTS_STAGE_DEFAULTS: react_stage(c); break;
    case SHIFTS_COMMIT_DEFAULTS: react_commit(c); break;
    case SHIFTS_ASSIGN: shifts_react_assign(c); break;
    case SHIFTS_UNASSIGN: shifts_react_unassign(c); break;
    case SHIFTS_ADD: shifts_react_add(c); break;
    case SHIFTS_REMOVE: shifts_react_remove(c); break;
    case SHIFTS_PUT_NOTE: shifts_react_note(c); break;
    default: break;
    }
}

void shifts_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    shifts_cmd_t c;
    if (slices == NULL || e == NULL || out == NULL || out->ev == NULL) return;
    if (slices[0] == NULL || slices[1] == NULL || slices[2] == NULL) return;
    c.s = slices[0];
    c.cal = slices[1];
    c.people = slices[2];
    c.cmd = e;
    c.out = out;
    dispatch(&c);
}
