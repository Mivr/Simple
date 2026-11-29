#include <string.h>

#include "systems/club/people/people/src/people_internal.h"

static bool zero_bytes(const uint8_t *p, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (p[i] != 0) return false;
    }
    return true;
}

static uint8_t person_problem(const people_slice_t *s, uint32_t person) {
    if (!people_exists(s, person)) return PEOPLE_REJECT_NO_PERSON;
    if (!people_active(s, person)) return PEOPLE_REJECT_REMOVED;
    return PEOPLE_VALID;
}

static uint8_t change_problem(const people_slice_t *s, const people_text_t *t) {
    if (!zero_bytes(t->reserved, sizeof t->reserved)) return PEOPLE_REJECT_BAD_COMMAND;
    return person_problem(s, t->person);
}

static uint8_t name_problem(const people_text_t *t) {
    if (!people_field_padded(t->text, sizeof t->text)) return PEOPLE_REJECT_BAD_NAME;
    if (!people_name_ok(people_field(t->text, sizeof t->text))) return PEOPLE_REJECT_BAD_NAME;
    return PEOPLE_VALID;
}

static uint8_t email_problem(const people_slice_t *s, const people_text_t *t, uint32_t *holder) {
    core_str_t email = people_field(t->text, sizeof t->text);
    if (!people_field_padded(t->text, sizeof t->text)) return PEOPLE_REJECT_BAD_EMAIL;
    if (email.len > 0 && !people_email_ok(email)) return PEOPLE_REJECT_BAD_EMAIL;
    *holder = people_holder(s, email, t->person);
    return *holder != 0 ? PEOPLE_REJECT_EMAIL_TAKEN : PEOPLE_VALID;
}

static void react_rename(const people_slice_t *s, const ev_t *command, rx_emit_t *out) {
    people_text_t t;
    uint8_t problem;
    if (!people_decoded(out, command, &t, sizeof t)) return;
    problem = change_problem(s, &t);
    if (problem == PEOPLE_VALID) problem = name_problem(&t);
    if (problem != PEOPLE_VALID) {
        people_reject(out, command, t.person, 0, problem);
        return;
    }
    if (memcmp(s->person[t.person - 1u].name, t.text, sizeof t.text) == 0) return;
    people_emit(out, command, PEOPLE_NAMED, &t, sizeof t);
}

static void react_set_email(const people_slice_t *s, const ev_t *command, rx_emit_t *out) {
    people_text_t t;
    uint32_t holder = 0;
    uint8_t problem;
    if (!people_decoded(out, command, &t, sizeof t)) return;
    problem = change_problem(s, &t);
    if (problem == PEOPLE_VALID) problem = email_problem(s, &t, &holder);
    if (problem != PEOPLE_VALID) {
        people_reject(out, command, t.person, holder, problem);
        return;
    }
    if (memcmp(s->person[t.person - 1u].email, t.text, sizeof t.text) == 0) return;
    people_emit(out, command, PEOPLE_EMAIL_SET, &t, sizeof t);
}

static void react_remove(const people_slice_t *s, const ev_t *command, rx_emit_t *out) {
    people_ref_t r;
    uint8_t problem = PEOPLE_VALID;
    if (!people_decoded(out, command, &r, sizeof r)) return;
    if (r.reserved != 0) problem = PEOPLE_REJECT_BAD_COMMAND;
    if (problem == PEOPLE_VALID && !people_exists(s, r.person)) problem = PEOPLE_REJECT_NO_PERSON;
    if (problem != PEOPLE_VALID) {
        people_reject(out, command, r.person, 0, problem);
        return;
    }
    if (!people_active(s, r.person)) return;
    people_emit(out, command, PEOPLE_REMOVED, &r, sizeof r);
}

void people_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const people_slice_t *s;
    if (slices == NULL || slices[0] == NULL || e == NULL || out == NULL) return;
    s = slices[0];
    switch (e->h.type) {
    case PEOPLE_ADD: people_react_add(s, e, out); break;
    case PEOPLE_RENAME: react_rename(s, e, out); break;
    case PEOPLE_SET_EMAIL: react_set_email(s, e, out); break;
    case PEOPLE_REMOVE: react_remove(s, e, out); break;
    default: break;
    }
}
