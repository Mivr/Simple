#include <stddef.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { CALL_BIT = 1u << VIVA_SYNC_COUNT_CALL };

void viva_sync_sync_on_clock_tick(viva_sync_sync *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    state->wake_s = 0;
    viva_sync_count_down(state, viva_sync_step_of(event->missed));
}

void viva_sync_sync_on_outcall_done(viva_sync_sync *state, const ev_head *head, const outcall_done *event) {
    (void)head;
    if (event->service != VIVA_SYNC_SERVICE) return;
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP; slot++) {
        viva_sync_asked *asked = &state->asked[slot];
        if (asked->used == 0 || asked->call != event->call || asked->operation != event->operation) continue;
        memset(asked, 0, sizeof *asked);
        return;
    }
}

typedef struct viva_sync_kept {
    viva_arg arg;
    uint32_t call;
    uint32_t call_left;
    uint32_t n_raised;
    uint32_t n_ignored;
    uint16_t operation;
    uint16_t fresh;
    uint8_t account_keys;
    uint8_t reserved[3];
} viva_sync_kept;

static void keep(const viva_sync_sync *state, viva_sync_kept *kept) {
    kept->arg = state->arg;
    kept->call = state->call;
    kept->call_left = state->left_s[VIVA_SYNC_COUNT_CALL];
    kept->n_raised = state->n_raised;
    kept->n_ignored = state->n_ignored;
    kept->operation = state->operation;
    kept->fresh = (uint16_t)(state->fresh & CALL_BIT);
    kept->account_keys = state->account_keys;
}

void viva_sync_sync_on_rt_started(viva_sync_sync *state, const ev_head *head, const ev_started *event) {
    viva_sync_kept kept;
    (void)head;
    (void)event;
    keep(state, &kept);
    memset(state, 0, offsetof(viva_sync_sync, asked));
    state->wake_s = 0;
    state->call = kept.call;
    state->n_raised = kept.n_raised;
    state->n_ignored = kept.n_ignored;
    state->account_keys = kept.account_keys;
    if (!viva_sync_operation_known(kept.operation)) return;
    state->arg = kept.arg;
    state->operation = kept.operation;
    state->left_s[VIVA_SYNC_COUNT_CALL] = kept.call_left;
    state->fresh = kept.fresh;
}

void viva_sync_sync_on_account_set(viva_sync_sync *state, const ev_head *head, const viva_account_set *event) {
    (void)head;
    state->account_keys = event->keys != 0 ? 1u : 0u;
    if (state->account_keys != 0) return;
    state->account_active = 0;
    state->account_wanted = 0;
}

void viva_sync_sync_on_run_wanted(viva_sync_sync *state, const ev_head *head, const sync_run_wanted *event) {
    (void)head;
    if (event->adapter != SYNC_ADAPTER_VIVA) return;
    state->pass_wanted = 1;
    state->wallets_wanted = 1;
    state->beneficiaries_wanted = 1;
    state->account_wanted = 1;
    state->left_s[VIVA_SYNC_COUNT_CONFIG] = 0;
    state->left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF] = 0;
    if (state->last_outcome == OUTCALL_OUTCOME_LIMITED) return;
    state->left_s[VIVA_SYNC_COUNT_RETRY] = 0;
    state->fail_streak = 0;
}

void viva_sync_sync_on_clock_wake(viva_sync_sync *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
