#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

static void begin_pass(viva_sync_sync *sync, const viva_arg *arg) {
    bool start_only = (arg->flags & VIVA_ARG_LAST_WINDOW) != 0 && arg->from_utc == 0;
    sync->pass_active = start_only ? 0 : 1;
    sync->pass_wanted = 0;
    sync->pass_started_utc = arg->now_utc;
    sync->pass_from_utc = arg->from_utc;
    sync->pass_to_utc = arg->pass_to_utc;
    sync->pass_cursor_utc = arg->from_utc;
    viva_sync_set_plain(sync, VIVA_SYNC_COUNT_PASS_RUNNING, VIVA_SYNC_RUNNING_S);
    viva_sync_set_plain(sync, VIVA_SYNC_COUNT_PASS_IDLE, VIVA_SYNC_IDLE_S);
}

static void begin_account(viva_sync_sync *sync, const viva_arg *arg) {
    sync->account_active = 1;
    sync->account_wanted = 0;
    sync->account_from_utc = arg->from_utc;
    sync->account_page = 1;
}

static void begin_call(viva_sync_sync *sync, uint16_t operation, const viva_arg *arg) {
    if (operation == VIVA_OP_SALES && (arg->flags & VIVA_ARG_FIRST_WINDOW) != 0) begin_pass(sync, arg);
    if (operation == VIVA_OP_ACCOUNT_TXNS && arg->page == 1) begin_account(sync, arg);
    if (operation == VIVA_OP_WALLETS) sync->wallets_wanted = 0;
    if (operation == VIVA_OP_BENEFICIARIES) sync->beneficiaries_wanted = 0;
}

static void ask_booked(viva_sync_sync *sync, uint32_t call, uint16_t operation) {
    uint32_t free_slot = VIVA_SYNC_ASKED_CAP;
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP; slot++) {
        if (sync->asked[slot].used == 0 && free_slot == VIVA_SYNC_ASKED_CAP) free_slot = slot;
    }
    if (free_slot == VIVA_SYNC_ASKED_CAP) free_slot = call % VIVA_SYNC_ASKED_CAP;
    sync->asked[free_slot] = (viva_sync_asked){.call = call, .operation = operation, .used = 1};
}

void viva_sync_sync_on_started(viva_sync_sync *state, const ev_head *head, const viva_started *event) {
    viva_arg arg;
    (void)head;
    if (viva_sync_operation_known(state->operation) || !viva_sync_operation_known(event->operation)) return;
    if (event->call != viva_sync_next_call(state->call)) return;
    memcpy(&arg, event->arg, sizeof arg);
    state->call = event->call;
    state->operation = event->operation;
    state->arg = arg;
    viva_sync_set_plain(state, VIVA_SYNC_COUNT_CALL, VIVA_SYNC_GIVE_UP_S);
    viva_sync_set_plain(state, VIVA_SYNC_COUNT_SPACING, VIVA_SYNC_SPACING_S);
    ask_booked(state, event->call, event->operation);
    begin_call(state, event->operation, &arg);
}

void viva_sync_sync_on_ended(viva_sync_sync *state, const ev_head *head, const viva_ended *event) {
    uint16_t operation = state->operation;
    if (!viva_sync_operation_known(operation) || event->call != state->call) return;
    if (event->operation != operation) return;
    state->operation = VIVA_SYNC_OPERATION_NONE;
    state->left_s[VIVA_SYNC_COUNT_CALL] = 0;
    viva_sync_end(state, head, operation, event);
}

bool viva_sync_asked_full(const viva_sync_sync *sync) {
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP; slot++) {
        if (sync->asked[slot].used == 0) return false;
    }
    return true;
}

uint32_t viva_sync_in_flight(const viva_sync_sync *sync) {
    uint32_t count = 0;
    if (sync == NULL) return 0;
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP; slot++) {
        if (sync->asked[slot].used != 0) count++;
    }
    return count;
}
