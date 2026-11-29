#include <string.h>

#include "systems/club/root/app/src/internal.h"

static bool die(app_t *a) {
    a->dead_ = true;
    a->n_pending_ = 0;
    return false;
}

static void queue(app_t *a, const ev_t *e, uint32_t corr) {
    ev_t *slot = &a->pending_[a->n_pending_++];
    *slot = *e;
    slot->h.corr = corr;
    slot->h.seq = 0;
}

bool app_flush(app_t *a) {
    uint64_t next = dlog_next_seq(&a->dlog_);
    if (a->dead_) {
        return die(a);
    }
    if (a->n_pending_ == 0) {
        return true;
    }
    if (next == 0) {
        return die(a);
    }
    for (size_t i = 0; i < a->n_pending_; i++) {
        a->pending_[i].h.seq = next + i;
    }
    if (dlog_append_batch(&a->dlog_, a->pending_, a->n_pending_, a->batch_io_, sizeof a->batch_io_) != DLOG_OK) {
        return die(a);
    }
    a->n_pending_ = 0;
    return true;
}

static bool is_rejection(const app_t *a, uint16_t type) {
    static const char suffix[] = ".rejected";
    const ev_type_t *row = hub_type(&a->hub_, type);
    size_t n = row == NULL ? 0 : strlen(row->name);
    size_t k = sizeof suffix - 1u;
    return n >= k && memcmp(row->name + n - k, suffix, k) == 0;
}

static void count_import(app_t *a, const ev_t *facts, size_t n) {
    if (a->import_ == NULL) {
        return;
    }
    a->import_->facts += n;
    for (size_t i = 0; i < n; i++) {
        a->import_->rejected += is_rejection(a, facts[i].h.type) ? 1u : 0u;
    }
}

static bool plain_facts(void *ctx, const ev_t *facts, size_t n) {
    app_t *a = ctx;
    if (a->dead_ || !app_flush(a) || n > APP_BATCH_MAX) {
        return die(a);
    }
    for (size_t i = 0; i < n; i++) {
        queue(a, &facts[i], 0);
    }
    if (!app_flush(a)) {
        return false;
    }
    count_import(a, facts, n);
    return true;
}

static bool queue_called(app_t *a) {
    club_called_t called = {a->call_.person, a->toolset_, a->tool_, a->call_.now_utc};
    uint64_t next = dlog_next_seq(&a->dlog_);
    ev_t e;
    if (next == 0 || !ev_put(&e, hub_type(&a->hub_, CLUB_CALLED), &called, sizeof called)) {
        return die(a);
    }
    a->corr_ = (uint32_t)(next + a->n_pending_);
    queue(a, &e, a->corr_);
    a->written_ = true;
    return true;
}

static bool tool_facts(void *ctx, const ev_t *facts, size_t n) {
    app_t *a = ctx;
    size_t need = n + (a->written_ ? 0u : 1u);
    if (!a->in_call_) {
        return plain_facts(ctx, facts, n);
    }
    if (a->dead_ || need > APP_BATCH_MAX) {
        return die(a);
    }
    if (a->n_pending_ + need > APP_BATCH_MAX && !app_flush(a)) {
        return false;
    }
    if (!a->written_ && !queue_called(a)) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        queue(a, &facts[i], a->corr_);
    }
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    app_t *a = ctx;
    (void)signal;
    a->signals_dropped_++;
}

hub_out_t app_plain_out(app_t *a) {
    return (hub_out_t){a, plain_facts, drop_signal};
}

hub_out_t app_tool_out(app_t *a) {
    return (hub_out_t){a, tool_facts, drop_signal};
}

void app_count_run(app_t *a, hub_rc_t rc) {
    if (rc == HUB_E_FAULT && a->faults_ < UINT32_MAX) {
        a->faults_++;
    }
}

static club_submit_rc_t tool_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    app_t *a = ctx;
    club_sink_t inner = hub_sink(&a->sink_);
    club_submit_rc_t rc;
    if (n_facts != NULL) {
        *n_facts = 0;
    }
    if (n_facts == NULL || (facts == NULL && cap > 0) || a->dead_) {
        return CLUB_SUBMIT_FAILED;
    }
    rc = inner.submit(inner.ctx, command, facts, cap, n_facts);
    if (rc == CLUB_SUBMIT_FAILED && !a->dead_) {
        app_count_run(a, HUB_E_FAULT);
    }
    return rc;
}

club_sink_t app_tool_sink(app_t *a) {
    return (club_sink_t){a, tool_submit};
}

bool app_end_call(app_t *a) {
    bool ok = !a->in_call_ || app_flush(a);
    a->in_call_ = false;
    a->written_ = false;
    return ok && !a->dead_;
}
