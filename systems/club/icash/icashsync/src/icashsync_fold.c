#include "systems/club/icash/icashsync/src/icashsync_internal.h"

static void start_pull(icash_slice_t *s, int64_t now, uint8_t phase) {
    s->pull_active = 1;
    s->pull_phase = phase;
    s->pull_wanted = 0;
    s->pull_started_utc = now;
    s->pull_offset = 0;
    s->pull_prev = 0;
    s->pull_count = 0;
}

static void start_groups(icash_slice_t *s, int64_t now) {
    start_pull(s, now, ICASH_PHASE_GROUPS);
    s->pull_unsorted = 0;
    s->skipped = 0;
}

static void start_items(icash_slice_t *s, int64_t now) {
    bool after_groups = s->pull_active != 0 && s->pull_phase == ICASH_PHASE_ITEMS;
    start_pull(s, now, ICASH_PHASE_ITEMS);
    s->pull_unsorted = s->sort_off;
    if (!after_groups) s->skipped = 0;
}

static void start_pass(icash_slice_t *s, const icash_arg_t *arg) {
    s->pass_active = 1;
    s->pass_wanted = 0;
    s->pass_started_utc = arg->now_utc;
    s->pass_from_utc = arg->from_utc;
    s->pass_offset = 0;
    s->pass_overflow = 0;
}

static void start_deleted(icash_slice_t *s, const icash_arg_t *arg) {
    s->deleted_active = 1;
    s->deleted_wanted = 0;
    s->deleted_started_utc = arg->now_utc;
    s->deleted_from_utc = arg->from_utc;
    s->deleted_offset = 0;
}

static void start_open(icash_slice_t *s, int64_t now) {
    s->open_active = 1;
    s->open_wanted = 0;
    s->open_started_utc = now;
    s->open_offset = 0;
    s->open_prev = 0;
    s->open_unsorted = 0;
}

static void start_detail(icash_slice_t *s, int64_t now) {
    if (s->detail_window_utc == 0 || now >= s->detail_window_utc + ICASH_DETAIL_WINDOW_S) {
        s->detail_window_utc = now;
        s->detail_calls = 1;
        return;
    }
    s->detail_calls = icash_add_saturating(s->detail_calls, 1);
}

static void start_cursor(icash_slice_t *s, uint16_t op, const icash_arg_t *arg) {
    if (op == ICASH_OP_RECEIPT) start_detail(s, arg->now_utc);
    if (arg->offset != 0) return;
    if (op == ICASH_OP_GROUPS) start_groups(s, arg->now_utc);
    if (op == ICASH_OP_ITEMS) start_items(s, arg->now_utc);
    if (op == ICASH_OP_COMPLETED) start_pass(s, arg);
    if (op == ICASH_OP_DELETED) start_deleted(s, arg);
    if (op == ICASH_OP_OPEN) start_open(s, arg->now_utc);
}

static void fold_started(icash_slice_t *s, const ev_t *event) {
    icash_started_t started;
    if (!ev_get(event, icash_type(ICASH_STARTED), &started, sizeof started)) return;
    if (started.call <= s->call || started.op == ICASH_OP_NONE || started.op > ICASH_OP_GROUP_UPDATE) return;
    s->call = started.call;
    s->op = started.op;
    s->arg = started.arg;
    s->started_utc = started.arg.now_utc;
    start_cursor(s, started.op, &started.arg);
}

static void fold_queued(icash_slice_t *s, const ev_t *event) {
    icash_queued_t queued;
    bool dropped = false;
    uint32_t index;
    if (!ev_get(event, icash_type(ICASH_QUEUED), &queued, sizeof queued)) return;
    for (index = 0; index < queued.n && index < ICASH_LISTED_IDS; index++) {
        uint32_t receipt = queued.ids[index];
        if (receipt == 0 || icash_is_queued(s, receipt)) continue;
        if (s->queue_len >= ICASH_QUEUE_CAP) {
            dropped = true;
            continue;
        }
        icash_queue_push(s, receipt);
    }
    if (queued.pass == ICASH_PASS_COMPLETED && (queued.overflow != 0 || dropped)) s->pass_overflow = 1;
}

static void fold_counts(icash_slice_t *s, const ev_t *event) {
    icash_counts_t counts;
    if (!ev_get(event, icash_type(ICASH_COUNTS), &counts, sizeof counts)) return;
    s->waiting = counts.waiting;
    s->failed = counts.failed;
}

static void fold_sync_requested(icash_slice_t *s, const ev_t *event) {
    icash_sync_requested_t requested;
    if (!ev_get(event, icash_type(ICASH_SYNC_REQUESTED), &requested, sizeof requested)) return;
    s->pull_wanted = 1;
    s->pass_wanted = 1;
    s->deleted_wanted = 1;
    s->open_wanted = 1;
    s->config_retry_utc = 0;
    if (s->last_outcome == CLUB_NET_LIMITED) return;
    s->retry_at_utc = 0;
    s->fail_streak = 0;
}

static void fold_rejected(icash_slice_t *s, const ev_t *event) {
    icash_rejected_t rejected;
    if (!ev_get(event, icash_type(ICASH_REJECTED), &rejected, sizeof rejected)) return;
    s->n_rejected = icash_add_saturating(s->n_rejected, 1);
}

void icash_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case ICASH_STARTED: fold_started(slice, event); break;
    case ICASH_ENDED: icash_fold_ended(slice, event); break;
    case ICASH_QUEUED: fold_queued(slice, event); break;
    case ICASH_COUNTS: fold_counts(slice, event); break;
    case ICASH_SYNC_REQUESTED: fold_sync_requested(slice, event); break;
    case ICASH_REJECTED: fold_rejected(slice, event); break;
    default: break;
    }
}
