#include <string.h>

#include "systems/club/people/people/src/people_internal.h"

static core_str_t add_name(const people_add_t *a) {
    return (core_str_t){a->text, a->name_len};
}

static core_str_t add_email(const people_add_t *a) {
    return (core_str_t){a->text + a->name_len, a->email_len};
}

static bool tail_is_zero(const people_add_t *a, size_t used) {
    size_t i;
    for (i = used; i < sizeof a->text; i++) {
        if (a->text[i] != 0) return false;
    }
    return true;
}

static uint8_t shape_problem(const people_add_t *a) {
    size_t used = (size_t)a->name_len + a->email_len;
    if (a->reserved[0] != 0 || a->reserved[1] != 0) return PEOPLE_REJECT_BAD_COMMAND;
    if (a->name_len > PEOPLE_NAME_BYTES || a->email_len > PEOPLE_EMAIL_BYTES) return PEOPLE_REJECT_BAD_COMMAND;
    if (used > sizeof a->text || !tail_is_zero(a, used)) return PEOPLE_REJECT_BAD_COMMAND;
    return PEOPLE_VALID;
}

static uint8_t text_problem(const people_add_t *a) {
    if (a->name_len == 0 && a->email_len == 0) return PEOPLE_REJECT_BAD_NAME;
    if (a->name_len > 0 && !people_name_ok(add_name(a))) return PEOPLE_REJECT_BAD_NAME;
    if (a->email_len > 0 && !people_email_ok(add_email(a))) return PEOPLE_REJECT_BAD_EMAIL;
    return PEOPLE_VALID;
}

static uint8_t room_problem(const people_slice_t *s, const people_add_t *a, uint32_t *holder) {
    *holder = a->email_len > 0 ? people_by_email(s, add_email(a)) : 0;
    if (*holder != 0) return PEOPLE_REJECT_EMAIL_TAKEN;
    if (s->n_people >= PEOPLE_CAP) return PEOPLE_REJECT_FULL;
    return PEOPLE_VALID;
}

static void emit_text(rx_emit_t *out, const ev_t *command, uint16_t type, uint32_t person, core_str_t text) {
    people_text_t t;
    memset(&t, 0, sizeof t);
    t.person = person;
    memcpy(t.text, text.ptr, text.len);
    people_emit(out, command, type, &t, sizeof t);
}

static void emit_added(const people_slice_t *s, const people_add_t *a, const ev_t *command, rx_emit_t *out) {
    uint32_t id = s->n_people + 1u;
    core_str_t name = a->name_len > 0 ? add_name(a) : people_local_part(add_email(a));
    emit_text(out, command, PEOPLE_ADDED, id, name);
    if (a->email_len > 0) emit_text(out, command, PEOPLE_EMAIL_SET, id, add_email(a));
}

void people_react_add(const people_slice_t *s, const ev_t *command, rx_emit_t *out) {
    people_add_t a;
    uint32_t holder = 0;
    uint8_t problem;
    if (!people_decoded(out, command, &a, sizeof a)) return;
    problem = shape_problem(&a);
    if (problem == PEOPLE_VALID) problem = text_problem(&a);
    if (problem == PEOPLE_VALID) problem = room_problem(s, &a, &holder);
    if (problem != PEOPLE_VALID) {
        people_reject(out, command, 0, holder, problem);
        return;
    }
    emit_added(s, &a, command, out);
}
