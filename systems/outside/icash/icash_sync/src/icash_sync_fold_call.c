#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static void start_pull(icash_sync_sync *sync, uint8_t phase) {
    sync->pull_active = 1;
    sync->pull_phase = phase;
    sync->pull_wanted = 0;
    sync->pull_offset = 0;
    sync->pull_prev = 0;
    sync->pull_count = 0;
    icash_sync_set_count(sync, ICASH_SYNC_COUNT_PULL, ICASH_SYNC_CATALOG_S);
}

static void start_items(icash_sync_sync *sync) {
    bool after_groups = sync->pull_active != 0 && sync->pull_phase == ICASH_SYNC_PHASE_ITEMS;
    start_pull(sync, ICASH_SYNC_PHASE_ITEMS);
    sync->pull_unsorted = sync->sort_off;
    if (!after_groups) sync->skipped = 0;
}

static void start_groups(icash_sync_sync *sync) {
    start_pull(sync, ICASH_SYNC_PHASE_GROUPS);
    sync->pull_unsorted = 0;
    sync->skipped = 0;
}

static void start_pass(icash_sync_sync *sync, const icash_arg *arg) {
    sync->pass_active = 1;
    sync->pass_wanted = 0;
    sync->pass_listed_utc = arg->now_utc;
    sync->pass_from_utc = arg->from_utc;
    sync->pass_offset = 0;
    sync->pass_overflow = 0;
    icash_sync_set_count(sync, ICASH_SYNC_COUNT_PASS_RUNNING, ICASH_SYNC_RECEIPTS_RUNNING_S);
    icash_sync_set_count(sync, ICASH_SYNC_COUNT_PASS_IDLE, ICASH_SYNC_RECEIPTS_IDLE_S);
}

static void start_deleted(icash_sync_sync *sync, const icash_arg *arg) {
    sync->deleted_active = 1;
    sync->deleted_wanted = 0;
    sync->deleted_from_utc = arg->from_utc;
    sync->deleted_offset = 0;
    icash_sync_set_count(sync, ICASH_SYNC_COUNT_DELETED, ICASH_SYNC_SIDE_PASS_S);
}

static void start_open(icash_sync_sync *sync) {
    sync->open_active = 1;
    sync->open_wanted = 0;
    sync->open_offset = 0;
    sync->open_prev = 0;
    sync->open_unsorted = 0;
    icash_sync_set_count(sync, ICASH_SYNC_COUNT_OPEN, ICASH_SYNC_SIDE_PASS_S);
}

static bool window_ended(int64_t window_utc, int64_t now_utc) {
    if (window_utc == 0) return true;
    if (now_utc < INT64_MIN + ICASH_SYNC_DETAIL_WINDOW_S) return false;
    return now_utc - ICASH_SYNC_DETAIL_WINDOW_S >= window_utc;
}

static void start_detail(icash_sync_sync *sync, int64_t now_utc) {
    if (window_ended(sync->detail_window_utc, now_utc)) {
        sync->detail_window_utc = now_utc;
        sync->detail_calls = 1;
        return;
    }
    sync->detail_calls = icash_sync_add(sync->detail_calls, 1);
}

static void start_cursor(icash_sync_sync *sync, uint16_t operation, const icash_arg *arg) {
    if (operation == ICASH_OP_RECEIPT) start_detail(sync, arg->now_utc);
    if (arg->offset != 0) return;
    if (operation == ICASH_OP_GROUPS) start_groups(sync);
    if (operation == ICASH_OP_ITEMS) start_items(sync);
    if (operation == ICASH_OP_COMPLETED) start_pass(sync, arg);
    if (operation == ICASH_OP_DELETED) start_deleted(sync, arg);
    if (operation == ICASH_OP_OPEN) start_open(sync);
}

void icash_sync_sync_on_started(icash_sync_sync *state, const ev_head *head, const icash_started *event) {
    icash_arg arg;
    (void)head;
    if (state->operation != ICASH_SYNC_OPERATION_NONE || event->call == state->call) return;
    if (!icash_sync_operation_known(event->operation)) return;
    memcpy(&arg, event->arg, sizeof arg);
    state->call = event->call;
    state->operation = event->operation;
    state->arg = arg;
    state->reason_set = 0;
    icash_sync_set_count(state, ICASH_SYNC_COUNT_CALL, ICASH_SYNC_GIVE_UP_S);
    start_cursor(state, event->operation, &arg);
}

static void count_relogin(icash_sync_sync *sync, const icash_ended *ended, int64_t seconds) {
    sync->relogins = icash_sync_up(sync->relogins);
    if (sync->relogins <= ICASH_SYNC_RELOGINS_MAX) return;
    sync->relogins = 0;
    icash_sync_fail(sync, ended, OUTCALL_OUTCOME_UNAUTHORIZED, seconds);
}

static void restart_unsorted(icash_sync_sync *sync) {
    sync->sort_off = 1;
    sync->pull_unsorted = 1;
    sync->pull_offset = 0;
    sync->pull_prev = 0;
    sync->pull_count = 0;
}

static void mark_not_configured(icash_sync_sync *sync, int64_t seconds) {
    sync->not_configured = 1;
    sync->config_set = 1;
    icash_sync_set_count(sync, ICASH_SYNC_COUNT_CONFIG, ICASH_SYNC_CONFIG_RETRY_S);
    icash_sync_stamp(&sync->last_failure_utc, seconds);
    sync->last_outcome = OUTCALL_OUTCOME_NOT_CONFIGURED;
}

static void stale_push(icash_sync_sync *sync) {
    if (!icash_sync_is_group_write(sync->operation)) return;
    sync->groups_before_push = 1;
    sync->pull_wanted = 1;
}

static void change_refused(icash_sync_sync *sync, int64_t seconds) {
    icash_sync_stamp(&sync->last_failure_utc, seconds);
    sync->last_outcome = OUTCALL_OUTCOME_REFUSED;
    sync->pull_wanted = 1;
}

static void apply_end(icash_sync_sync *sync, const icash_ended *ended, const icash_done *done, int64_t seconds) {
    uint8_t outcome = icash_sync_outcome_of(ended->outcome);
    if (ended->note == ICASH_NOTE_NOT_CONFIGURED) mark_not_configured(sync, seconds);
    else if (ended->note == ICASH_NOTE_STALE) stale_push(sync);
    else if (done->answer == ICASH_ANSWER_LOGGED_IN || done->answer == ICASH_ANSWER_SESSION_LOST) {
        if ((done->flags & ICASH_DONE_LOGIN_ASKED) == 0) count_relogin(sync, ended, seconds);
    } else if (done->answer == ICASH_ANSWER_SORT_REFUSED) restart_unsorted(sync);
    else if (done->answer == ICASH_ANSWER_CHANGE_REFUSED) change_refused(sync, seconds);
    else if (outcome == OUTCALL_OUTCOME_OK) icash_sync_succeed(sync, done, seconds);
    else icash_sync_fail(sync, ended, outcome, seconds);
}

void icash_sync_sync_on_ended(icash_sync_sync *state, const ev_head *head, const icash_ended *event) {
    icash_ended ended = *event;
    icash_done done;
    if (!icash_sync_operation_known(state->operation) || event->call != state->call) return;
    memcpy(&done, event->done, sizeof done);
    ended.operation = state->operation;
    apply_end(state, &ended, &done, icash_sync_seconds(head->time_us));
    state->operation = ICASH_SYNC_OPERATION_NONE;
    state->reason_set = 0;
}

void icash_sync_sync_on_unsure(icash_sync_sync *state, const ev_head *head, const icash_unsure *event) {
    icash_ended ended = {.operation = event->operation, .note = ICASH_NOTE_NONE};
    bool found = false;
    for (uint32_t index = 0; index < ICASH_SYNC_BOOK_CAP && !found; index++) {
        icash_sync_sent *sent = &state->book[index];
        found = sent->open != 0 && sent->change == event->change && sent->operation == event->operation;
        if (found) sent->open = 0;
    }
    if (!found || !icash_sync_is_write(event->operation)) return;
    icash_sync_fail(state, &ended, OUTCALL_OUTCOME_UNKNOWN, icash_sync_seconds(head->time_us));
}

void icash_sync_sync_on_refusal_text(icash_sync_sync *state, const ev_head *head, const icash_refusal_text *event) {
    (void)head;
    if (!icash_sync_operation_known(state->operation) || event->call != state->call) return;
    memcpy(state->reason, event->reason, sizeof state->reason);
    state->reason_call = event->call;
    state->reason_set = 1;
}
