#include "systems/club/feedback/requests/src/requests_internal.h"

static bool status_is_malformed(const requests_status_t *x) {
    if (x->at <= 0 || x->from != 0 || x->reserved != 0 || x->note_len > REQUESTS_NOTE_MAX) return true;
    if (!requests_all_zero(x->note + x->note_len, (size_t)(REQUESTS_NOTE_MAX - x->note_len))) return true;
    return x->duplicate_of != 0 && x->status != REQUESTS_STATUS_DUPLICATE;
}

static bool is_same_status(const requests_entry_t *r, const requests_status_t *x) {
    if (x->status != r->status) return false;
    return x->status != REQUESTS_STATUS_DUPLICATE || x->duplicate_of == r->duplicate_of;
}

static uint8_t withdrawal_problem(const requests_entry_t *r, const requests_status_t *x) {
    bool by_author = x->by == r->author;
    if (r->status == REQUESTS_STATUS_WITHDRAWN && !by_author) return REQUESTS_REJECT_WITHDRAWN;
    if (x->status != REQUESTS_STATUS_WITHDRAWN) return REQUESTS_FINE;
    if (!by_author) return REQUESTS_REJECT_NOT_AUTHOR;
    if (!requests_is_open(r->status)) return REQUESTS_REJECT_CLOSED;
    return REQUESTS_FINE;
}

static bool is_bad_duplicate(const requests_slice_t *s, const requests_status_t *x) {
    const requests_entry_t *original;
    if (x->status != REQUESTS_STATUS_DUPLICATE) return false;
    original = requests_get(s, x->duplicate_of);
    return original == NULL || x->duplicate_of == x->request || original->status == REQUESTS_STATUS_DUPLICATE;
}

static uint8_t status_problem(const requests_view_t *v, const requests_status_t *x) {
    const requests_entry_t *r = requests_get(v->list, x->request);
    uint8_t problem;
    if (status_is_malformed(x)) return REQUESTS_REJECT_MALFORMED;
    if (x->by == 0) return REQUESTS_REJECT_NOBODY;
    if (r == NULL) return REQUESTS_REJECT_UNKNOWN;
    if (x->status == 0 || x->status > REQUESTS_STATUS_LAST) return REQUESTS_REJECT_BAD_STATUS;
    if (!requests_text_ok(x->note, x->note_len, false)) return REQUESTS_REJECT_BAD_TEXT;
    if (is_same_status(r, x)) return REQUESTS_REJECT_SAME_STATUS;
    problem = withdrawal_problem(r, x);
    if (problem != REQUESTS_FINE) return problem;
    if (is_bad_duplicate(v->list, x)) return REQUESTS_REJECT_BAD_DUPLICATE;
    if (v->history->n_changes >= REQUESTS_CHANGES_CAP) return REQUESTS_REJECT_CHANGES_FULL;
    return REQUESTS_FINE;
}

void requests_react_set_status(const requests_view_t *v, const ev_t *cmd, rx_emit_t *out) {
    requests_status_t x;
    uint8_t problem;
    if (!ev_get(cmd, requests_row(REQUESTS_SET_STATUS), &x, sizeof x)) return;
    problem = status_problem(v, &x);
    if (problem != REQUESTS_FINE) {
        requests_refuse(out, cmd, x.request, problem, 0);
        return;
    }
    x.from = requests_get(v->list, x.request)->status;
    requests_reply(out, cmd, REQUESTS_STATUS_SET, &x, sizeof x);
}
