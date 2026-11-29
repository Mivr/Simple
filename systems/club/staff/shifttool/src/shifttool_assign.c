#include <string.h>

#include "systems/club/staff/shifttool/src/shifttool_impl.h"

typedef struct {
    shifts_event_t ev;
    uint8_t position;
    uint8_t slot;
    uint32_t person;
    shifttool_extras_t x;
} assign_args_t;

static const char *const k_assign[] = {"event_id",   "date",     "position",  "slot", "person",
                                       "start_time", "end_time", "pay_cents", "note"};
static const shifttool_names_t k_assign_names = {k_assign, sizeof k_assign / sizeof k_assign[0]};

static const char *const k_unassign[] = {"event_id", "date", "person", "position", "slot"};
static const shifttool_names_t k_unassign_names = {k_unassign, sizeof k_unassign / sizeof k_unassign[0]};

uint8_t shifttool_open_slot(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, bool highest) {
    size_t n = shifttool_view(c, ev), i;
    uint8_t slot = 0;
    for (i = 0; i < n; i++) {
        const shifts_shift_t *x = &c->ctx->view[i];
        if (x->position != position || x->person != 0) continue;
        slot = x->slot;
        if (!highest) break;
    }
    return slot;
}

bool shifttool_no_open(const shifttool_call_t *c, uint8_t position) {
    *c->is_error = true;
    shifttool_put(c->text, "no open ");
    shifttool_put_pos(c, position);
    shifttool_line(c, " shift on this event; give slot, or use add_shift");
    return false;
}

static bool held_shift(shifttool_call_t *call, const assign_args_t *args, shifts_shift_t *held) {
    size_t count = shifttool_view(call, &args->ev), at;
    for (at = 0; at < count; at++) {
        if (call->ctx->view[at].person != args->person) continue;
        *held = call->ctx->view[at];
        return true;
    }
    return false;
}

static bool default_slot(shifttool_call_t *call, assign_args_t *args) {
    shifts_shift_t held;
    bool holds = held_shift(call, args, &held);
    if (holds && held.position == args->position) {
        args->slot = held.slot;
        return true;
    }
    args->slot = shifttool_open_slot(call, &args->ev, args->position, false);
    if (args->slot != 0) return true;
    if (holds) return shifttool_refuse_twice(call, args->person, held.position, held.slot);
    return shifttool_no_open(call, args->position);
}

static bool read_assign(shifttool_call_t *c, assign_args_t *a) {
    memset(a, 0, sizeof *a);
    if (!shifttool_read_event(c, &a->ev) || !shifttool_read_position(c, true, &a->position)) return false;
    if (!shifttool_read_slot(c, &a->slot) || !shifttool_read_person(c, true, &a->person)) return false;
    if (!shifttool_read_extras(c, &a->x)) return false;
    return a->slot != 0 || default_slot(c, a);
}

static bool build_assign(shifttool_call_t *c, const assign_args_t *a, shifts_put_t *put) {
    const shifts_shift_t *current = shifttool_find_shift(c, &a->ev, a->position, a->slot);
    shifts_shift_t none;
    memset(&none, 0, sizeof none);
    memset(put, 0, sizeof *put);
    memcpy(put->event, a->ev.id, CLUB_ID_BYTES);
    put->position = a->position;
    put->slot = a->slot;
    put->person = a->person;
    return shifttool_offsets(c, &a->ev, &a->x, current == NULL ? &none : current, put);
}

static void put_assigned(shifttool_call_t *c, const assign_args_t *a, shifttool_outcome_t outcome) {
    if (outcome == SHIFTTOOL_CHANGED) {
        shifttool_put(c->text, "Assigned ");
        shifttool_put_who(c, a->person);
        shifttool_put(c->text, " to ");
    } else {
        shifttool_put(c->text, "Unchanged: ");
        shifttool_put_who(c, a->person);
        shifttool_put(c->text, " is already on ");
    }
    shifttool_put_key(c, a->position, a->slot);
    shifttool_line(c, ".");
}

void shifttool_finish_event(shifttool_call_t *c, shifts_event_t *ev, uint8_t position, uint8_t slot) {
    if (!shifttool_refresh(c, ev)) ev->state = SHIFTS_STATE_ORPHAN;
    shifttool_put_block(c, ev);
    if (slot != 0) shifttool_overlaps(c, ev, position, slot);
    shifttool_put_warning(c);
}

bool shifttool_assign_shift(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    assign_args_t a;
    shifts_put_t put;
    shifttool_outcome_t outcome;
    if (!shifttool_begin(ctx, args, &k_assign_names, text, is_error, &c)) return shifttool_done(&c);
    if (!read_assign(&c, &a) || !build_assign(&c, &a, &put)) return shifttool_done(&c);
    if (!shifttool_note_room(&c, &a.ev, a.position, a.slot, &a.x)) return shifttool_done(&c);
    outcome = shifttool_submit(&c, SHIFTS_ASSIGN, &put, sizeof put);
    if (outcome == SHIFTTOOL_REFUSED || outcome == SHIFTTOOL_NOT_RECORDED) {
        shifttool_answer_failure(&c, outcome);
        return shifttool_done(&c);
    }
    put_assigned(&c, &a, outcome);
    shifttool_note(&c, &a.ev, a.position, a.slot, &a.x);
    shifttool_finish_event(&c, &a.ev, a.position, a.slot);
    return shifttool_done(&c);
}

static bool person_key(shifttool_call_t *c, assign_args_t *a) {
    shifts_shift_t held;
    if (held_shift(c, a, &held)) {
        a->position = held.position;
        a->slot = held.slot;
        return true;
    }
    *c->is_error = true;
    shifttool_put_who(c, a->person);
    shifttool_line(c, " has no shift on this event");
    return false;
}

static bool read_unassign(shifttool_call_t *c, assign_args_t *a) {
    bool by_key = shifttool_given(c, "position") || shifttool_given(c, "slot");
    memset(a, 0, sizeof *a);
    if (!shifttool_read_event(c, &a->ev) || !shifttool_read_person(c, false, &a->person)) return false;
    if (!shifttool_read_position(c, false, &a->position) || !shifttool_read_slot(c, &a->slot)) return false;
    if (a->person != 0 && !by_key) return person_key(c, a);
    if (a->person != 0 || a->position == 0) return shifttool_fail(c, "give person, or position and slot");
    if (a->slot == 0) return shifttool_fail(c, "give slot with position");
    return true;
}

static void put_unassigned(shifttool_call_t *c, const assign_args_t *a, uint32_t was, shifttool_outcome_t outcome) {
    if (outcome == SHIFTTOOL_CHANGED) {
        shifttool_put(c->text, "Unassigned ");
        shifttool_put_who(c, was);
        shifttool_put(c->text, " from ");
        shifttool_put_key(c, a->position, a->slot);
        shifttool_line(c, ".");
        return;
    }
    shifttool_put(c->text, "Unchanged: ");
    shifttool_put_key(c, a->position, a->slot);
    shifttool_line(c, " was already open.");
}

bool shifttool_unassign_shift(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    assign_args_t a;
    shifts_key_t key;
    const shifts_shift_t *x;
    uint32_t was;
    shifttool_outcome_t outcome;
    if (!shifttool_begin(ctx, args, &k_unassign_names, text, is_error, &c)) return shifttool_done(&c);
    if (!read_unassign(&c, &a)) return shifttool_done(&c);
    x = shifttool_find_shift(&c, &a.ev, a.position, a.slot);
    was = x == NULL ? 0 : x->person;
    memset(&key, 0, sizeof key);
    memcpy(key.event, a.ev.id, CLUB_ID_BYTES);
    key.position = a.position;
    key.slot = a.slot;
    outcome = shifttool_submit(&c, SHIFTS_UNASSIGN, &key, sizeof key);
    if (outcome == SHIFTTOOL_REFUSED || outcome == SHIFTTOOL_NOT_RECORDED) {
        shifttool_answer_failure(&c, outcome);
        return shifttool_done(&c);
    }
    put_unassigned(&c, &a, was, outcome);
    shifttool_finish_event(&c, &a.ev, a.position, 0);
    return shifttool_done(&c);
}
