#include "systems/club/base/hub/src/hub_internal.h"

typedef struct {
    const hub_sink_t *sink;
    ev_t *facts;
    size_t cap;
    size_t n;
} submission_t;

static bool copy_facts(void *ctx, const ev_t *facts, size_t n) {
    submission_t *s = ctx;
    size_t i;
    for (i = 0; i < n && s->n + i < s->cap; i++) s->facts[s->n + i] = facts[i];
    s->n += n;
    return s->sink->out.facts(s->sink->out.ctx, facts, n);
}

static void pass_signal(void *ctx, const ev_t *signal) {
    const submission_t *s = ctx;
    s->sink->out.signal(s->sink->out.ctx, signal);
}

static club_submit_rc_t submit_result(hub_rc_t rc, size_t produced, size_t cap) {
    if (rc == HUB_E_TYPE || rc == HUB_E_KIND) return CLUB_SUBMIT_BAD_COMMAND;
    if (rc != HUB_OK) return CLUB_SUBMIT_FAILED;
    return produced > cap ? CLUB_SUBMIT_TOO_MANY_FACTS : CLUB_SUBMIT_OK;
}

static bool sink_usable(const hub_sink_t *s) {
    return s != NULL && s->out.facts != NULL && s->out.signal != NULL;
}

static club_submit_rc_t submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    submission_t s = {ctx, facts, cap, 0};
    hub_out_t out = {&s, copy_facts, pass_signal};
    hub_rc_t rc;
    if (n_facts == NULL) return CLUB_SUBMIT_FAILED;
    *n_facts = 0;
    if (facts == NULL && cap > 0) return CLUB_SUBMIT_FAILED;
    if (command == NULL) return CLUB_SUBMIT_BAD_COMMAND;
    if (!sink_usable(s.sink)) return CLUB_SUBMIT_FAILED;
    rc = hub_run(s.sink->hub, command, &out, NULL);
    *n_facts = s.n;
    return submit_result(rc, s.n, cap);
}

club_sink_t hub_sink(hub_sink_t *s) {
    return (club_sink_t){s, submit};
}

static bool store_facts(void *ctx, const ev_t *facts, size_t n) {
    hub_memlog_t *m = ctx;
    size_t i;
    if (m == NULL || m->facts == NULL || m->n_facts > m->facts_cap || n > m->facts_cap - m->n_facts) return false;
    for (i = 0; i < n; i++) {
        m->facts[m->n_facts] = facts[i];
        m->facts[m->n_facts].h.seq = m->n_facts + 1u;
        m->n_facts++;
    }
    return true;
}

static void store_signal(void *ctx, const ev_t *signal) {
    hub_memlog_t *m = ctx;
    if (m == NULL) return;
    if (m->signals == NULL || m->n_signals >= m->signals_cap) {
        m->signals_lost++;
        return;
    }
    m->signals[m->n_signals] = *signal;
    m->n_signals++;
}

hub_out_t hub_memlog_out(hub_memlog_t *m) {
    return (hub_out_t){m, store_facts, store_signal};
}

hub_rc_t hub_memlog_replay(hub_t *h, const hub_memlog_t *m) {
    size_t i;
    hub_rc_t rc;
    if (h == NULL || !h->ready_) return HUB_E_NOT_READY;
    if (m == NULL || (m->facts == NULL && m->n_facts > 0)) return HUB_E_ARG;
    for (i = 0; i < m->n_facts; i++) {
        rc = hub_replay(h, &m->facts[i]);
        if (rc != HUB_OK) return rc;
    }
    return HUB_OK;
}
