#include <string.h>

#include "systems/club/people/people/people.h"

core_str_t pfx_s(const char *c) {
    return core_str_from_cstr(c);
}

enum { RING_SLOTS = 16 };

static ev_t g_ring[RING_SLOTS];
static unsigned g_next;

const ev_t *pfx_ev(uint16_t type, const void *payload, size_t n) {
    ev_t *e = &g_ring[g_next++ % RING_SLOTS];
    memset(e, 0, sizeof *e);
    if (!ev_put(e, people_type(type), payload, n)) memset(e, 0xEE, sizeof *e);
    return e;
}

people_text_t pfx_text(uint32_t person, const char *text) {
    people_text_t t;
    size_t n = strlen(text);
    memset(&t, 0, sizeof t);
    t.person = person;
    memcpy(t.text, text, n < sizeof t.text ? n : sizeof t.text);
    return t;
}

people_add_t pfx_add_payload(const char *name, const char *email) {
    people_add_t a;
    size_t nl = strlen(name), el = strlen(email);
    memset(&a, 0, sizeof a);
    if (nl + el > sizeof a.text) return a;
    a.name_len = (uint8_t)nl;
    a.email_len = (uint8_t)el;
    memcpy(a.text, name, nl);
    memcpy(a.text + nl, email, el);
    return a;
}

const ev_t *pfx_add(const char *name, const char *email) {
    people_add_t a = pfx_add_payload(name, email);
    return pfx_ev(PEOPLE_ADD, &a, sizeof a);
}

const ev_t *pfx_rename(uint32_t person, const char *name) {
    people_text_t t = pfx_text(person, name);
    return pfx_ev(PEOPLE_RENAME, &t, sizeof t);
}

const ev_t *pfx_set_email(uint32_t person, const char *email) {
    people_text_t t = pfx_text(person, email);
    return pfx_ev(PEOPLE_SET_EMAIL, &t, sizeof t);
}

const ev_t *pfx_remove(uint32_t person) {
    people_ref_t r = {person, 0};
    return pfx_ev(PEOPLE_REMOVE, &r, sizeof r);
}

const ev_t *pfx_fact(uint16_t type, uint32_t person, const char *text) {
    people_text_t t = pfx_text(person, text);
    people_ref_t r = {person, 0};
    if (type == PEOPLE_REMOVED) return pfx_ev(type, &r, sizeof r);
    return pfx_ev(type, &t, sizeof t);
}

unsigned pfx_react(const people_slice_t *s, const ev_t *command, ev_t *out, uint8_t cap) {
    const void *slices[1];
    rx_emit_t emit;
    slices[0] = s;
    emit.ev = out;
    emit.n = 0;
    emit.cap = cap;
    people_react(slices, command, &emit);
    return emit.n;
}

unsigned pfx_apply(people_slice_t *s, const ev_t *command, ev_t *out) {
    unsigned n = pfx_react(s, command, out, PEOPLE_MAX_EMIT), i;
    for (i = 0; i < n && i < PEOPLE_MAX_EMIT; i++) people_fold(s, &out[i]);
    return n;
}

unsigned pfx_run(people_slice_t *s, const ev_t *command) {
    ev_t out[PEOPLE_MAX_EMIT];
    return pfx_apply(s, command, out);
}

uint32_t pfx_person(people_slice_t *s, const char *name, const char *email) {
    ev_t out[PEOPLE_MAX_EMIT];
    people_text_t t;
    if (pfx_apply(s, pfx_add(name, email), out) == 0) return 0;
    if (!ev_get(&out[0], people_type(PEOPLE_ADDED), &t, sizeof t)) return 0;
    return t.person;
}

people_rejected_t pfx_rejected(const ev_t *e) {
    people_rejected_t r;
    memset(&r, 0xFF, sizeof r);
    if (!ev_get(e, people_type(PEOPLE_REJECTED), &r, sizeof r)) memset(&r, 0xFF, sizeof r);
    return r;
}

uint8_t pfx_reason(const people_slice_t *s, const ev_t *command) {
    ev_t out[PEOPLE_MAX_EMIT];
    if (pfx_react(s, command, out, PEOPLE_MAX_EMIT) != 1) return 0xFE;
    return pfx_rejected(&out[0]).reason;
}

people_text_t pfx_text_of(const ev_t *e) {
    people_text_t t;
    memset(&t, 0xFF, sizeof t);
    if (!ev_get(e, people_type(e->h.type), &t, sizeof t)) memset(&t, 0xFF, sizeof t);
    return t;
}

void pfx_fill(people_slice_t *s, uint32_t n) {
    uint32_t i;
    char name[16] = "Person 000";
    for (i = 1; i <= n; i++) {
        name[7] = (char)('0' + i / 100);
        name[8] = (char)('0' + i / 10 % 10);
        name[9] = (char)('0' + i % 10);
        people_fold(s, pfx_fact(PEOPLE_ADDED, i, name));
    }
}

bool pfx_is(core_str_t value, const char *expected) {
    return core_str_eq(value, core_str_from_cstr(expected));
}
