#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_fuzz.h"

enum { CALL_BIT = 1, AGE_BIT = 1u << VIVA_SYNC_COUNTS, SPAN_MOST = 4 * 86400 };

static viva_sync_sync expected;

bool fuzz_known(uint16_t operation) {
    return operation >= VIVA_OP_SALES && operation <= VIVA_OP_TOKEN;
}

uint32_t fuzz_next(uint32_t call) {
    return call == UINT32_MAX ? 1u : call + 1u;
}

uint32_t fuzz_left_after(const viva_sync_sync *sync, uint32_t count, uint32_t step_s) {
    if (((uint32_t)sync->fresh >> count) & 1u) return sync->left_s[count];
    return sync->left_s[count] > step_s ? sync->left_s[count] - step_s : 0u;
}

static bool same(const viva_sync_sync *after) {
    return memcmp(&expected, after, sizeof expected) == 0;
}

static bool tick_holds(const viva_sync_sync *before, const viva_sync_sync *after, const unsigned char *payload) {
    clock_tick tick;
    memcpy(&tick, payload, sizeof tick);
    uint32_t step = tick.missed == UINT32_MAX ? UINT32_MAX : tick.missed + 1u;
    expected = *before;
    for (uint32_t count = 0; count < VIVA_SYNC_COUNTS; count++) expected.left_s[count] = fuzz_left_after(before, count, step);
    if (before->failing != 0 && (before->fresh & AGE_BIT) == 0) {
        expected.failing_age_s = UINT32_MAX - before->failing_age_s < step ? UINT32_MAX : before->failing_age_s + step;
    }
    expected.fresh = 0;
    expected.wake_s = 0;
    return same(after);
}

static bool wake_holds(const viva_sync_sync *before, const viva_sync_sync *after, const unsigned char *payload) {
    clock_wake wake;
    uint32_t asked;
    memcpy(&wake, payload, sizeof wake);
    asked = wake.after_s == 0 ? 1u : wake.after_s;
    expected = *before;
    if (before->wake_s == 0 || asked < before->wake_s) expected.wake_s = asked;
    return same(after);
}

static bool restart_holds(const viva_sync_sync *before, const viva_sync_sync *after) {
    memset(&expected, 0, sizeof expected);
    expected.account_keys = before->account_keys;
    memcpy(expected.asked, before->asked, sizeof expected.asked);
    memcpy(expected.pending, before->pending, sizeof expected.pending);
    memcpy(expected.raised, before->raised, sizeof expected.raised);
    expected.call = before->call;
    expected.n_raised = before->n_raised;
    expected.n_ignored = before->n_ignored;
    if (fuzz_known(before->operation)) {
        expected.arg = before->arg;
        expected.operation = before->operation;
        expected.left_s[VIVA_SYNC_COUNT_CALL] = before->left_s[VIVA_SYNC_COUNT_CALL];
        expected.fresh = (uint16_t)(before->fresh & CALL_BIT);
    }
    return same(after);
}

static bool wanted_holds(const viva_sync_sync *before, const viva_sync_sync *after, const unsigned char *payload) {
    sync_run_wanted wanted;
    memcpy(&wanted, payload, sizeof wanted);
    expected = *before;
    if (wanted.adapter == SYNC_ADAPTER_VIVA) {
        expected.pass_wanted = expected.wallets_wanted = expected.beneficiaries_wanted = expected.account_wanted = 1;
        expected.left_s[VIVA_SYNC_COUNT_CONFIG] = 0;
        expected.left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF] = 0;
        if (before->last_outcome != OUTCALL_OUTCOME_LIMITED) {
            expected.left_s[VIVA_SYNC_COUNT_RETRY] = 0;
            expected.fail_streak = 0;
        }
    }
    return same(after);
}

static bool done_fold_holds(const viva_sync_sync *before, const viva_sync_sync *after, const unsigned char *payload) {
    outcall_done done;
    memcpy(&done, payload, sizeof done);
    expected = *before;
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP && done.service == VIVA_SYNC_SERVICE; slot++) {
        viva_sync_asked *asked = &expected.asked[slot];
        if (asked->used == 0 || asked->call != done.call || asked->operation != done.operation) continue;
        memset(asked, 0, sizeof *asked);
        break;
    }
    return same(after);
}

static bool span_bad(const viva_arg *arg) {
    if (arg->from_utc <= 0 || arg->pass_to_utc <= arg->from_utc) return true;
    return (uint64_t)arg->pass_to_utc - (uint64_t)arg->from_utc > SPAN_MOST;
}

static void sales_model(const viva_arg *arg) {
    if (span_bad(arg)) {
        expected.pass_wanted = 1;
    } else if (expected.pass_active != 0) {
        expected.pass_cursor_utc = arg->from_utc < expected.pass_cursor_utc ? arg->from_utc : expected.pass_cursor_utc;
    } else {
        expected.pass_active = 1;
        expected.pass_started_utc = arg->now_utc;
        expected.pass_from_utc = arg->from_utc;
        expected.pass_to_utc = arg->pass_to_utc;
        expected.pass_cursor_utc = arg->from_utc;
    }
}

static bool again_holds(const viva_sync_sync *before, const viva_sync_sync *after, const unsigned char *payload) {
    viva_pull_again again;
    memcpy(&again, payload, sizeof again);
    viva_arg arg;
    memcpy(&arg, again.arg, sizeof arg);
    expected = *before;
    if (again.operation == VIVA_OP_SALES) sales_model(&arg);
    if (again.operation == VIVA_OP_WALLETS) expected.wallets_wanted = 1;
    if (again.operation == VIVA_OP_BENEFICIARIES) expected.beneficiaries_wanted = 1;
    if (again.operation == VIVA_OP_ACCOUNT_TXNS) {
        expected.account_wanted = 1;
        if (before->account_active != 0 && arg.from_utc == before->account_from_utc && arg.page >= 1 &&
            arg.page < before->account_page) {
            expected.account_page = arg.page;
        }
    }
    return same(after);
}

bool fuzz_fold_holds(const viva_sync_sync *before, const viva_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record) {
    if (entry == &clock_tick_entry) return tick_holds(before, after, record->payload);
    if (entry == &clock_wake_entry) return wake_holds(before, after, record->payload);
    if (entry == &ev_rt_started_entry) return restart_holds(before, after);
    if (entry == &sync_run_wanted_entry) return wanted_holds(before, after, record->payload);
    if (entry == &outcall_done_entry) return done_fold_holds(before, after, record->payload);
    if (entry == &viva_pull_again_entry) return again_holds(before, after, record->payload);
    return fuzz_book_holds(before, after, entry, record);
}
