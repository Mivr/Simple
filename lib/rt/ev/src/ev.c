/* lib/rt/ev/src/ev.c: the event envelope and the type table check. See ev.h for the contract. */
#include "lib/rt/ev/ev.h"

#include <string.h>

/* The checks ev_put and ev_get share: a usable type row and an exact payload size. */
static bool row_ok(const ev_type_t *t, size_t n) {
    return t != NULL && t->id != 0 && t->payload <= EV_PAYLOAD_BYTES && n == t->payload;
}

bool ev_put(ev_t *e, const ev_type_t *t, const void *payload, size_t n) {
    if (e == NULL || !row_ok(t, n) || (n != 0 && payload == NULL)) {
        return false;
    }
    memset(e, 0, sizeof *e);
    e->h.type = t->id;
    e->h.ver = t->ver;
    if (n != 0) {
        memcpy(e->p.b, payload, n);
    }
    return true;
}

bool ev_get(const ev_t *e, const ev_type_t *t, void *out, size_t n) {
    if (e == NULL || !row_ok(t, n) || (n != 0 && out == NULL)) {
        return false;
    }
    if (e->h.type != t->id || e->h.ver != t->ver) {
        return false;
    }
    if (n != 0) {
        memcpy(out, e->p.b, n);
    }
    return true;
}

static bool row_valid(const ev_type_t *r) {
    bool cls_ok = r->cls == EV_DURABLE || r->cls == EV_SESSION || r->cls == EV_EPHEMERAL;
    return r->id != 0 && r->payload <= EV_PAYLOAD_BYTES && cls_ok && r->name != NULL && r->name[0] != '\0';
}

bool ev_table_check(const ev_type_t *tab, size_t n) {
    if (tab == NULL || n == 0) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (!row_valid(&tab[i])) {
            return false;
        }
        for (size_t j = 0; j < i; j++) {
            if (tab[j].id == tab[i].id || strcmp(tab[j].name, tab[i].name) == 0) {
                return false;
            }
        }
    }
    return true;
}
