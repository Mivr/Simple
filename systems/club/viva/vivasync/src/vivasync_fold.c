#include "systems/club/viva/vivasync/src/vivasync_internal.h"

static void begin_pass(viva_slice_t *sync, const viva_arg_t *arg) {
    bool start_only = (arg->flags & VIVA_ARG_LAST_WINDOW) != 0 && arg->from_utc == 0;
    sync->pass_active = start_only ? 0 : 1;
    sync->pass_wanted = 0;
    sync->pass_started_utc = arg->now_utc;
    sync->pass_from_utc = arg->from_utc;
    sync->pass_to_utc = arg->pass_to_utc;
    sync->pass_cursor_utc = arg->from_utc;
}

static void begin_account(viva_slice_t *sync, const viva_arg_t *arg) {
    sync->account_active = 1;
    sync->account_wanted = 0;
    sync->account_from_utc = arg->from_utc;
    sync->account_page = 1;
}

static void begin_call(viva_slice_t *sync, uint16_t operation, const viva_arg_t *arg) {
    if (operation == VIVA_OP_SALES && (arg->flags & VIVA_ARG_FIRST_WINDOW) != 0) begin_pass(sync, arg);
    if (operation == VIVA_OP_ACCOUNT_TXNS && arg->page == 1) begin_account(sync, arg);
    if (operation == VIVA_OP_WALLETS) sync->wallets_wanted = 0;
    if (operation == VIVA_OP_BENEFICIARIES) sync->beneficiaries_wanted = 0;
}

static void fold_started(viva_slice_t *sync, const ev_t *event) {
    viva_started_t started;
    if (!ev_get(event, viva_type(VIVA_STARTED), &started, sizeof started)) return;
    if (started.call <= sync->call || started.op == VIVA_OP_NONE || started.op > VIVA_OP_ACCOUNT_TXNS) return;
    sync->call = started.call;
    sync->op = started.op;
    sync->arg = started.arg;
    sync->started_utc = started.arg.now_utc;
    begin_call(sync, started.op, &started.arg);
}

static void fold_sync_requested(viva_slice_t *sync, const ev_t *event) {
    viva_sync_requested_t requested;
    if (!ev_get(event, viva_type(VIVA_SYNC_REQUESTED), &requested, sizeof requested)) return;
    sync->pass_wanted = 1;
    sync->wallets_wanted = 1;
    sync->beneficiaries_wanted = 1;
    sync->account_wanted = 1;
    sync->config_retry_utc = 0;
    sync->account_off_until_utc = 0;
    if (sync->last_outcome == CLUB_NET_LIMITED) return;
    sync->retry_at_utc = 0;
    sync->fail_streak = 0;
}

void viva_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case VIVA_STARTED: fold_started(slice, event); break;
    case VIVA_ENDED: viva_fold_ended(slice, event); break;
    case VIVA_SYNC_REQUESTED: fold_sync_requested(slice, event); break;
    default: break;
    }
}
