#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { SPAN_MAX_S = (VIVA_SYNC_PASS_NIGHTS_MAX + 1) * 86400 };

static void sales_again(viva_sync_sync *state, const viva_arg *arg) {
    if (arg->from_utc <= 0 || arg->pass_to_utc <= arg->from_utc || arg->pass_to_utc - arg->from_utc > SPAN_MAX_S) {
        state->pass_wanted = 1;
        return;
    }
    if (state->pass_active != 0) {
        if (arg->from_utc < state->pass_cursor_utc) state->pass_cursor_utc = arg->from_utc;
        return;
    }
    state->pass_active = 1;
    state->pass_started_utc = arg->now_utc;
    state->pass_from_utc = arg->from_utc;
    state->pass_to_utc = arg->pass_to_utc;
    state->pass_cursor_utc = arg->from_utc;
}

static void account_again(viva_sync_sync *state, const viva_arg *arg) {
    state->account_wanted = 1;
    if (state->account_active == 0 || arg->from_utc != state->account_from_utc) return;
    if (arg->page >= 1 && arg->page < state->account_page) state->account_page = arg->page;
}

void viva_sync_sync_on_pull_again(viva_sync_sync *state, const ev_head *head, const viva_pull_again *event) {
    viva_arg arg;
    (void)head;
    memcpy(&arg, event->arg, sizeof arg);
    if (event->operation == VIVA_OP_SALES) sales_again(state, &arg);
    if (event->operation == VIVA_OP_WALLETS) state->wallets_wanted = 1;
    if (event->operation == VIVA_OP_BENEFICIARIES) state->beneficiaries_wanted = 1;
    if (event->operation == VIVA_OP_ACCOUNT_TXNS) account_again(state, &arg);
}
