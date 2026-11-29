#include "systems/club/people/people/src/people_internal.h"

static const people_person_t *record_of(const people_slice_t *s, uint32_t person) {
    if (!people_exists(s, person)) return NULL;
    return &s->person[person - 1u];
}

static uint32_t last_id(const people_slice_t *s) {
    return s->n_people < PEOPLE_CAP ? s->n_people : PEOPLE_CAP;
}

uint32_t people_holder(const people_slice_t *s, core_str_t email, uint32_t except) {
    uint32_t id;
    if (s == NULL || email.ptr == NULL || email.len == 0 || email.len > PEOPLE_EMAIL_BYTES) return 0;
    for (id = 1; id <= last_id(s); id++) {
        const people_person_t *p = &s->person[id - 1u];
        if (id == except || p->active == 0) continue;
        if (people_email_equal(people_field(p->email, PEOPLE_EMAIL_BYTES), email)) return id;
    }
    return 0;
}

uint32_t people_by_email(const people_slice_t *s, core_str_t email) {
    return people_holder(s, email, 0);
}

bool people_exists(const people_slice_t *s, uint32_t person) {
    return s != NULL && person >= 1 && person <= last_id(s);
}

bool people_active(const people_slice_t *s, uint32_t person) {
    const people_person_t *p = record_of(s, person);
    return p != NULL && p->active != 0;
}

core_str_t people_name(const people_slice_t *s, uint32_t person) {
    const people_person_t *p = record_of(s, person);
    if (p == NULL) return (core_str_t){NULL, 0};
    return people_field(p->name, PEOPLE_NAME_BYTES);
}

core_str_t people_email(const people_slice_t *s, uint32_t person) {
    const people_person_t *p = record_of(s, person);
    if (p == NULL) return (core_str_t){NULL, 0};
    return people_field(p->email, PEOPLE_EMAIL_BYTES);
}

uint32_t people_count(const people_slice_t *s) {
    return s == NULL ? 0 : s->n_people;
}
