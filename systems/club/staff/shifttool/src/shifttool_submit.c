#include <string.h>

#include "systems/club/staff/shifttool/src/shifttool_impl.h"

static const ev_type_t *row_of(uint16_t type) {
    size_t i;
    for (i = 0; i < shifts_n_types; i++) {
        if (shifts_types[i].id == type) return &shifts_types[i];
    }
    return NULL;
}

shifttool_outcome_t shifttool_submit(shifttool_call_t *c, uint16_t type, const void *payload, size_t bytes) {
    ev_t command;
    size_t i;
    memset(&command, 0, sizeof command);
    c->n_facts = 0;
    if (!ev_put(&command, row_of(type), payload, bytes)) return SHIFTTOOL_NOT_RECORDED;
    if (club_submit(&c->ctx->env, &command, c->ctx->facts, SHIFTTOOL_FACTS_CAP, &c->n_facts) != CLUB_SUBMIT_OK) {
        c->n_facts = 0;
        return SHIFTTOOL_NOT_RECORDED;
    }
    for (i = 0; i < c->n_facts; i++) {
        if (c->ctx->facts[i].h.type == SHIFTS_REJECTED) return SHIFTTOOL_REFUSED;
    }
    return c->n_facts == 0 ? SHIFTTOOL_UNCHANGED : SHIFTTOOL_CHANGED;
}

bool shifttool_fact(const shifttool_call_t *c, uint16_t type, void *out, size_t bytes) {
    size_t i;
    for (i = 0; i < c->n_facts && i < SHIFTTOOL_FACTS_CAP; i++) {
        if (c->ctx->facts[i].h.type == type) return ev_get(&c->ctx->facts[i], row_of(type), out, bytes);
    }
    return false;
}

static const char *const k_plain[] = {
    [SHIFTS_REJECT_FULL_POSITIONS] = "there are 32 positions already; change one with set_position and its id.",
    [SHIFTS_REJECT_FULL_SERIES] = "64 series have default shifts already; clear one with an empty list.",
    [SHIFTS_REJECT_FULL_EVENTS] = "the shift store is full (704 events).",
    [SHIFTS_REJECT_FULL_EVENT] = "this event has 16 shifts already.",
    [SHIFTS_REJECT_FULL_NOTES] = "the note store is full (512 notes); clear notes with an empty note.",
    [SHIFTS_REJECT_NO_EVENT] = "the event is not in the calendar.",
    [SHIFTS_REJECT_NO_SERIES] = "the series is not in the calendar.",
    [SHIFTS_REJECT_BAD_TIME] = "the shift must end after it starts and lie within a day of the event.",
    [SHIFTS_REJECT_BAD_PAY] = "pay must be from 0 to 1000000 cents.",
    [SHIFTS_REJECT_BAD_TEXT] = "the text is not allowed.",
    [SHIFTS_REJECT_NAME_TAKEN] = "a position with that name exists already.",
    [SHIFTS_REJECT_BAD_DEFAULTS] = "a default set holds at most 12 shifts in 12 lines.",
};

_Static_assert(SHIFTS_POSITIONS_CAP == 32 && SHIFTS_SERIES_CAP == 64 && SHIFTS_PER_EVENT == 16,
               "the refusal lines name the capacities");
_Static_assert(SHIFTS_NOTES_CAP == 512 && SHIFTS_PAY_MAX_CENTS == 1000000 && SHIFTS_DEFAULT_SHIFTS_CAP == 12,
               "the refusal lines name the capacities");

static void put_taken(const shifttool_call_t *c, const shifts_rejected_t *r) {
    if (r->command == SHIFTS_REMOVE) {
        shifttool_put_who(c, r->person);
        shifttool_put(c->text, " is on ");
        shifttool_put_key(c, r->position, r->slot);
        shifttool_put(c->text, "; unassign it first.");
        return;
    }
    shifttool_put_key(c, r->position, r->slot);
    shifttool_put(c->text, " is taken by ");
    shifttool_put_who(c, r->person);
    shifttool_put(c->text, "; unassign it first.");
}

static void put_reason(const shifttool_call_t *c, const shifts_rejected_t *r) {
    if (r->reason == SHIFTS_REJECT_NO_POSITION) {
        shifttool_put(c->text, "position ");
        core_buf_put_u64(c->text, r->position);
        shifttool_put(c->text, " does not exist.");
    } else if (r->reason == SHIFTS_REJECT_NO_SHIFT) {
        shifttool_put(c->text, "this event has no ");
        shifttool_put_key(c, r->position, r->slot);
        core_buf_put_char(c->text, '.');
    } else if (r->reason == SHIFTS_REJECT_NO_PERSON) {
        shifttool_put(c->text, "person #");
        core_buf_put_u64(c->text, r->person);
        shifttool_put(c->text, " is unknown or not active.");
    } else if (r->reason == SHIFTS_REJECT_TWICE) {
        shifttool_put_who(c, r->person);
        shifttool_put(c->text, " is already on ");
        shifttool_put_key(c, r->position, r->slot);
        shifttool_put(c->text, " of this event.");
    } else if (r->reason == SHIFTS_REJECT_TAKEN) {
        put_taken(c, r);
    } else if (r->reason < sizeof k_plain / sizeof k_plain[0] && k_plain[r->reason] != NULL) {
        shifttool_put(c->text, k_plain[r->reason]);
    } else {
        shifttool_put(c->text, "the command was malformed.");
    }
}

void shifttool_put_refusal(const shifttool_call_t *c, const char *prefix) {
    shifts_rejected_t r;
    memset(&r, 0, sizeof r);
    if (!shifttool_fact(c, SHIFTS_REJECTED, &r, sizeof r)) r.reason = SHIFTS_REJECT_MALFORMED;
    shifttool_put(c->text, prefix);
    put_reason(c, &r);
    core_buf_put_char(c->text, '\n');
}

bool shifttool_refuse_twice(const shifttool_call_t *call, uint32_t person, uint8_t position, uint8_t slot) {
    shifts_rejected_t refusal;
    memset(&refusal, 0, sizeof refusal);
    refusal.command = SHIFTS_ASSIGN;
    refusal.reason = SHIFTS_REJECT_TWICE;
    refusal.position = position;
    refusal.slot = slot;
    refusal.person = person;
    *call->is_error = true;
    shifttool_put(call->text, "Refused: ");
    put_reason(call, &refusal);
    core_buf_put_char(call->text, '\n');
    return false;
}

bool shifttool_answer_failure(shifttool_call_t *c, shifttool_outcome_t outcome) {
    if (outcome == SHIFTTOOL_NOT_RECORDED) return shifttool_fail(c, "the change could not be recorded");
    *c->is_error = true;
    shifttool_put_refusal(c, "Refused: ");
    return false;
}
