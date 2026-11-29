#include "systems/club/feedback/requests/src/requests_internal.h"

typedef struct {
    uint16_t declared;
    const textparts_state_t *state;
} text_slot_t;

static const uint16_t part_fact_of_field[] = {0, REQUESTS_TITLE_PART, REQUESTS_BODY_PART, REQUESTS_COMMENT_PART};

static bool find_comment_text(const requests_comments_t *c, uint32_t owner, text_slot_t *slot) {
    const requests_comment_entry_t *x;
    if (owner == 0 || owner > c->n_comments || owner > REQUESTS_COMMENTS_CAP) return false;
    x = &c->comment[owner - 1u];
    slot->declared = x->len;
    slot->state = &x->state;
    return true;
}

static bool find_text(const requests_view_t *v, uint8_t field, uint32_t owner, text_slot_t *slot) {
    const requests_entry_t *r;
    if (field == REQUESTS_FIELD_COMMENT) return find_comment_text(v->comments, owner, slot);
    r = requests_get(v->list, owner);
    if (r == NULL) return false;
    if (field == REQUESTS_FIELD_TITLE) {
        slot->declared = r->title_len;
        slot->state = &r->title_state;
    } else {
        slot->declared = v->bodies->body[owner - 1u].len;
        slot->state = &v->bodies->body[owner - 1u].state;
    }
    return true;
}

static bool part_is_expected(const text_slot_t *slot, const textparts_part_t *p) {
    size_t reached;
    if (slot->declared == 0 || textparts_complete(slot->state)) return false;
    if (p->part == 0) {
        reached = p->len;
    } else if (p->part == slot->state->next_part && p->n_parts == slot->state->n_parts) {
        reached = (size_t)slot->state->len + p->len;
    } else {
        return false;
    }
    if (reached > slot->declared) return false;
    return p->part + 1u != p->n_parts || reached == slot->declared;
}

static uint8_t part_problem(const requests_view_t *v, const textparts_part_t *p, uint32_t *owner) {
    text_slot_t slot;
    bool decoded = club_id_to_u32(p->owner, owner);
    if (!decoded) *owner = 0;
    if (!textparts_part_ok(p) || p->field < REQUESTS_FIELD_TITLE || p->field > REQUESTS_FIELD_COMMENT || !decoded) {
        return REQUESTS_REJECT_MALFORMED;
    }
    if (!find_text(v, p->field, *owner, &slot)) return REQUESTS_REJECT_UNKNOWN;
    if (!requests_text_ok(p->text, p->len, p->field != REQUESTS_FIELD_TITLE)) return REQUESTS_REJECT_BAD_TEXT;
    if (!part_is_expected(&slot, p)) return REQUESTS_REJECT_TEXT_NOT_EXPECTED;
    return REQUESTS_FINE;
}

void requests_react_put_text(const requests_view_t *v, const ev_t *cmd, rx_emit_t *out) {
    textparts_part_t p;
    uint32_t owner = 0;
    uint8_t problem;
    if (!ev_get(cmd, requests_row(REQUESTS_PUT_TEXT), &p, sizeof p)) return;
    problem = part_problem(v, &p, &owner);
    if (problem != REQUESTS_FINE) {
        requests_refuse(out, cmd, owner, problem, p.field);
        return;
    }
    requests_reply(out, cmd, part_fact_of_field[p.field], &p, sizeof p);
}
