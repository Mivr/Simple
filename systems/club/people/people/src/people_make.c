#include <string.h>

#include "systems/club/people/people/src/people_internal.h"

static bool fits(core_str_t s, size_t cap) {
    return (s.ptr != NULL || s.len == 0) && s.len <= cap;
}

static void copy_bytes(char *dst, core_str_t s) {
    if (s.len > 0) memcpy(dst, s.ptr, s.len);
}

static bool put(ev_t *command, uint16_t type, const void *payload, size_t n) {
    return ev_put(command, people_type(type), payload, n);
}

bool people_make_add(ev_t *command, core_str_t email, core_str_t name) {
    people_add_t a;
    core_str_t stored = name;
    if (command == NULL || !fits(email, PEOPLE_EMAIL_BYTES) || !fits(name, PEOPLE_NAME_BYTES)) return false;
    if (core_str_eq(name, people_local_part(email))) stored.len = 0;
    if (stored.len == 0 && email.len == 0) return false;
    if (stored.len + email.len > PEOPLE_ADD_TEXT_BYTES) return false;
    memset(&a, 0, sizeof a);
    a.name_len = (uint8_t)stored.len;
    a.email_len = (uint8_t)email.len;
    copy_bytes(a.text, stored);
    copy_bytes(a.text + stored.len, email);
    return put(command, PEOPLE_ADD, &a, sizeof a);
}

static bool make_text(ev_t *command, uint16_t type, uint32_t person, core_str_t text) {
    people_text_t t;
    if (command == NULL || !fits(text, sizeof t.text)) return false;
    memset(&t, 0, sizeof t);
    t.person = person;
    copy_bytes(t.text, text);
    return put(command, type, &t, sizeof t);
}

bool people_make_rename(ev_t *command, uint32_t person, core_str_t name) {
    return make_text(command, PEOPLE_RENAME, person, name);
}

bool people_make_set_email(ev_t *command, uint32_t person, core_str_t email) {
    return make_text(command, PEOPLE_SET_EMAIL, person, email);
}

bool people_make_remove(ev_t *command, uint32_t person) {
    people_ref_t r;
    if (command == NULL) return false;
    memset(&r, 0, sizeof r);
    r.person = person;
    return put(command, PEOPLE_REMOVE, &r, sizeof r);
}
