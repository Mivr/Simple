#include <string.h>

#include "systems/club/people/people/src/people_internal.h"

static void count_unapplied(people_slice_t *s) {
    if (s->n_rejected < UINT32_MAX) s->n_rejected++;
}

static people_person_t *known(people_slice_t *s, uint32_t person) {
    if (person == 0 || person > s->n_people || person > PEOPLE_CAP) return NULL;
    return &s->person[person - 1u];
}

static void fold_added(people_slice_t *s, const ev_t *e) {
    people_text_t t;
    people_person_t *p;
    if (!ev_get(e, people_type(PEOPLE_ADDED), &t, sizeof t)) return;
    if (t.person == 0 || t.person > PEOPLE_CAP || t.person - 1u > s->n_people) {
        count_unapplied(s);
        return;
    }
    p = &s->person[t.person - 1u];
    p->id = t.person;
    p->active = 1;
    memset(p->reserved, 0, sizeof p->reserved);
    memcpy(p->name, t.text, sizeof p->name);
    if (t.person > s->n_people) s->n_people = t.person;
}

static void fold_text(people_slice_t *s, const ev_t *e, uint16_t type) {
    people_text_t t;
    people_person_t *p;
    if (!ev_get(e, people_type(type), &t, sizeof t)) return;
    p = known(s, t.person);
    if (p == NULL) {
        count_unapplied(s);
        return;
    }
    memcpy(type == PEOPLE_NAMED ? p->name : p->email, t.text, sizeof t.text);
}

static void fold_removed(people_slice_t *s, const ev_t *e) {
    people_ref_t r;
    people_person_t *p;
    if (!ev_get(e, people_type(PEOPLE_REMOVED), &r, sizeof r)) return;
    p = known(s, r.person);
    if (p == NULL) {
        count_unapplied(s);
        return;
    }
    p->active = 0;
}

static void fold_rejected(people_slice_t *s, const ev_t *e) {
    people_rejected_t r;
    if (ev_get(e, people_type(PEOPLE_REJECTED), &r, sizeof r)) count_unapplied(s);
}

void people_fold(void *slice, const ev_t *e) {
    people_slice_t *s = slice;
    if (s == NULL || e == NULL) return;
    switch (e->h.type) {
    case PEOPLE_ADDED: fold_added(s, e); break;
    case PEOPLE_NAMED:
    case PEOPLE_EMAIL_SET: fold_text(s, e, e->h.type); break;
    case PEOPLE_REMOVED: fold_removed(s, e); break;
    case PEOPLE_REJECTED: fold_rejected(s, e); break;
    default: break;
    }
}
