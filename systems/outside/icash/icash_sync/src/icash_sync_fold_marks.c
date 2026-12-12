#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

void icash_sync_sync_on_queued(icash_sync_sync *state, const ev_head *head, const icash_queued *event) {
    bool dropped = false;
    (void)head;
    for (uint32_t index = 0; index < event->count && index < ICASH_LISTED_IDS; index++) {
        uint32_t receipt = event->ids[index];
        if (receipt == 0 || icash_sync_is_queued(state, receipt)) continue;
        if (state->queue_len >= ICASH_SYNC_QUEUE_CAP) {
            dropped = true;
            continue;
        }
        icash_sync_queue_push(state, receipt);
    }
    if (event->listing == ICASH_LISTING_COMPLETED && (event->overflow != 0 || dropped)) state->pass_overflow = 1;
}

static void fetch_again(icash_sync_sync *sync, uint32_t receipt) {
    if (receipt == 0 || icash_sync_is_queued(sync, receipt)) return;
    icash_sync_queue_push(sync, receipt);
}

void icash_sync_sync_on_pull_again(icash_sync_sync *state, const ev_head *head, const icash_pull_again *event) {
    icash_arg arg;
    (void)head;
    memcpy(&arg, event->arg, sizeof arg);
    if (event->operation == ICASH_OP_ITEMS || event->operation == ICASH_OP_GROUPS) state->pull_wanted = 1;
    if (event->operation == ICASH_OP_COMPLETED) state->pass_wanted = 1;
    if (event->operation == ICASH_OP_DELETED) state->deleted_wanted = 1;
    if (event->operation == ICASH_OP_OPEN) state->open_wanted = 1;
    if (event->operation == ICASH_OP_RECEIPT) fetch_again(state, arg.item_id);
}

void icash_sync_sync_on_clock_tick(icash_sync_sync *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    icash_sync_count_down(state, icash_sync_step_of(event->missed));
    state->wake_s = 0;
}

void icash_sync_sync_on_clock_wake(icash_sync_sync *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void icash_sync_sync_on_rt_started(icash_sync_sync *state, const ev_head *head, const ev_started *event) {
    icash_arg arg = state->arg;
    icash_sync_sent book[ICASH_SYNC_BOOK_CAP];
    uint32_t call = state->call, call_left = state->left_s[ICASH_SYNC_COUNT_CALL], book_next = state->book_next;
    uint16_t operation = state->operation, fresh = state->fresh & 1u;
    (void)head;
    (void)event;
    memcpy(book, state->book, sizeof book);
    memset(state, 0, sizeof *state);
    memcpy(state->book, book, sizeof book);
    state->book_next = book_next;
    if (!icash_sync_operation_known(operation)) return;
    state->arg = arg;
    state->call = call;
    state->operation = operation;
    state->left_s[ICASH_SYNC_COUNT_CALL] = call_left;
    state->fresh = fresh;
}

static bool would_change(const icash_sync_sync *sync) {
    if (sync->pull_wanted == 0 || sync->pass_wanted == 0 || sync->deleted_wanted == 0 || sync->open_wanted == 0) {
        return true;
    }
    if (sync->retry_set != 0 && sync->last_outcome != OUTCALL_OUTCOME_LIMITED) return true;
    return sync->config_set != 0;
}

void icash_sync_sync_on_run_wanted(icash_sync_sync *state, const ev_head *head, const sync_run_wanted *event) {
    (void)head;
    if (event->adapter != SYNC_ADAPTER_ICASH || !would_change(state)) return;
    state->pull_wanted = 1;
    state->pass_wanted = 1;
    state->deleted_wanted = 1;
    state->open_wanted = 1;
    state->config_set = 0;
    state->left_s[ICASH_SYNC_COUNT_CONFIG] = 0;
    if (state->last_outcome == OUTCALL_OUTCOME_LIMITED) return;
    state->retry_set = 0;
    state->left_s[ICASH_SYNC_COUNT_RETRY] = 0;
    state->fail_streak = 0;
}

void icash_sync_sync_on_change_done(icash_sync_sync *state, const ev_head *head, const pos_change_done *event) {
    icash_sync_book_forward(state, head, event->change, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
}

void icash_sync_sync_on_change_refused(icash_sync_sync *state, const ev_head *head, const pos_failure *event) {
    icash_sync_book_forward(state, head, event->change, OUTSIDE_FOREIGN_POS_CHANGE_REFUSED);
}

void icash_sync_sync_on_category_done(icash_sync_sync *state, const ev_head *head, const pos_category_done *event) {
    icash_sync_book_forward(state, head, event->change, OUTSIDE_FOREIGN_POS_CATEGORY_DONE);
}

void icash_sync_sync_on_category_refused(icash_sync_sync *state, const ev_head *head, const pos_failure *event) {
    icash_sync_book_forward(state, head, event->change, OUTSIDE_FOREIGN_POS_CATEGORY_REFUSED);
}
