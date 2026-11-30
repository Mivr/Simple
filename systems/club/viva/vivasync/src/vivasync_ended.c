#include "systems/club/viva/vivasync/src/vivasync_internal.h"

static int64_t doubling_delay(int64_t base, uint8_t streak, int64_t cap) {
    int64_t delay = base << (streak > 0 ? streak - 1u : 0u);
    return delay < cap ? delay : cap;
}

static uint8_t next_streak(uint8_t streak) {
    return streak < VIVA_STREAK_MAX ? (uint8_t)(streak + 1u) : streak;
}

static uint32_t add_saturating(uint32_t total, uint32_t more) {
    return more > UINT32_MAX - total ? UINT32_MAX : total + more;
}

static void back_off_limited(viva_slice_t *sync, uint16_t retry_after_s, int64_t moment) {
    int64_t wait = retry_after_s < VIVA_RETRY_AFTER_MAX_S ? retry_after_s : VIVA_RETRY_AFTER_MAX_S;
    sync->limited_streak = next_streak(sync->limited_streak);
    if (wait == 0) wait = doubling_delay(VIVA_LIMITED_BASE_S, sync->limited_streak, VIVA_RETRY_CAP_S);
    sync->retry_at_utc = moment + wait;
}

static void fail(viva_slice_t *sync, const viva_ended_t *ended, int64_t moment) {
    sync->last_failure_utc = moment;
    sync->last_outcome = ended->outcome;
    if (sync->failing_since_utc == 0) sync->failing_since_utc = moment;
    if (ended->outcome == CLUB_NET_LIMITED) {
        back_off_limited(sync, ended->retry_after_s, moment);
        return;
    }
    sync->fail_streak = next_streak(sync->fail_streak);
    sync->retry_at_utc = moment + doubling_delay(VIVA_RETRY_BASE_S, sync->fail_streak, VIVA_RETRY_CAP_S);
}

static void sales_done(viva_slice_t *sync, const viva_done_t *done) {
    int64_t window = viva_window_s(sync);
    sync->pass_cursor_utc = done->to_utc != 0 ? done->to_utc : sync->arg.to_utc;
    if ((sync->arg.flags & VIVA_ARG_LAST_WINDOW) != 0 || sync->pass_cursor_utc >= sync->pass_to_utc) {
        sync->pass_active = 0;
    }
    if (done->rows >= VIVA_WINDOW_GROW_ROWS || window >= VIVA_WINDOW_MAX_S) return;
    sync->window_s = (uint32_t)(window * 2 < VIVA_WINDOW_MAX_S ? window * 2 : VIVA_WINDOW_MAX_S);
}

static bool account_list_ended(const viva_slice_t *sync, const viva_done_t *done) {
    if (done->answer == VIVA_ANSWER_END || (done->flags & VIVA_DONE_LIST_COMPLETE) != 0) return true;
    return sync->account_page >= VIVA_ACCOUNT_PAGES_MAX;
}

static void account_done(viva_slice_t *sync, const viva_done_t *done, int64_t moment) {
    sync->account_off = 0;
    if (account_list_ended(sync, done)) {
        sync->account_active = 0;
        sync->account_done_utc = moment;
        return;
    }
    sync->account_page++;
}

static void succeed(viva_slice_t *sync, uint16_t operation, const viva_done_t *done, int64_t moment) {
    sync->last_ok_utc = moment;
    sync->fail_streak = 0;
    sync->limited_streak = 0;
    sync->failing_since_utc = 0;
    sync->not_configured = 0;
    sync->skipped = add_saturating(sync->skipped, done->skipped);
    if (operation == VIVA_OP_SALES) sales_done(sync, done);
    if (operation == VIVA_OP_WALLETS) sync->wallets_done_utc = moment;
    if (operation == VIVA_OP_BENEFICIARIES) sync->beneficiaries_done_utc = moment;
    if (operation == VIVA_OP_ACCOUNT_TXNS) account_done(sync, done, moment);
}

static void mark_not_configured(viva_slice_t *sync, int64_t moment) {
    sync->not_configured = 1;
    sync->config_retry_utc = moment + VIVA_CONFIG_RETRY_S;
    sync->last_failure_utc = moment;
    sync->last_outcome = CLUB_NET_NOT_CONFIGURED;
}

static void turn_account_off(viva_slice_t *sync, int64_t moment) {
    sync->account_off = 1;
    sync->account_off_until_utc = moment + VIVA_ACCOUNT_OFF_S;
    sync->account_active = 0;
}

static void halve_window(viva_slice_t *sync) {
    int64_t half = viva_window_s(sync) / 2;
    sync->window_s = (uint32_t)(half > VIVA_WINDOW_MIN_S ? half : VIVA_WINDOW_MIN_S);
}

static void apply_end(viva_slice_t *sync, uint16_t operation, const viva_ended_t *ended, int64_t moment) {
    if (ended->note == VIVA_NOTE_NOT_CONFIGURED) {
        mark_not_configured(sync, moment);
    } else if (ended->note == VIVA_NOTE_ACCOUNT_OFF) {
        turn_account_off(sync, moment);
    } else if (ended->done.answer == VIVA_ANSWER_TOKEN) {
        return;
    } else if (operation == VIVA_OP_SALES && ended->outcome == CLUB_NET_TOO_LARGE &&
               viva_window_s(sync) > VIVA_WINDOW_MIN_S) {
        halve_window(sync);
    } else if (ended->outcome == CLUB_NET_OK) {
        succeed(sync, operation, &ended->done, moment);
    } else {
        fail(sync, ended, moment);
    }
}

void viva_fold_ended(viva_slice_t *sync, const ev_t *event) {
    viva_ended_t ended;
    uint16_t operation = sync->op;
    if (!ev_get(event, viva_type(VIVA_ENDED), &ended, sizeof ended)) return;
    if (operation == VIVA_OP_NONE || ended.call != sync->call) return;
    sync->op = VIVA_OP_NONE;
    apply_end(sync, operation, &ended, ended.now_utc != 0 ? ended.now_utc : sync->started_utc);
}
