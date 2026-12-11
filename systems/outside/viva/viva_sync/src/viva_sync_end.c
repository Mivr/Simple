#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { HTTP_UNAUTHORIZED = 401 };

static void begin_failing(viva_sync_sync *sync, const ev_head *head) {
    int64_t moment = viva_sync_seconds(head->time_us);
    if (sync->failing == 0) {
        sync->failing = 1;
        sync->failing_age_s = 0;
        sync->night_known = 0;
        sync->fresh = (uint16_t)(sync->fresh | VIVA_SYNC_FRESH_AGE);
    }
    if (sync->night_known != 0 || moment <= 0) return;
    sync->failing_night = eutime_night(moment, VIVA_SYNC_UTC_OFFSET_S);
    sync->night_known = 1;
}

static void fail(viva_sync_sync *sync, const ev_head *head, const viva_ended *ended) {
    uint8_t outcome = viva_sync_outcome_of(ended->outcome);
    uint32_t wait;
    sync->last_outcome = outcome;
    begin_failing(sync, head);
    if (outcome != OUTCALL_OUTCOME_LIMITED) {
        sync->fail_streak = viva_sync_up(sync->fail_streak);
        viva_sync_set_count(sync, VIVA_SYNC_COUNT_RETRY, viva_sync_doubling(VIVA_SYNC_RETRY_BASE_S, sync->fail_streak));
        return;
    }
    sync->limited_streak = viva_sync_up(sync->limited_streak);
    wait = ended->retry_after_s < VIVA_SYNC_RETRY_AFTER_MAX_S ? ended->retry_after_s : VIVA_SYNC_RETRY_AFTER_MAX_S;
    if (wait == 0) wait = viva_sync_doubling(VIVA_SYNC_LIMITED_BASE_S, sync->limited_streak);
    viva_sync_set_count(sync, VIVA_SYNC_COUNT_RETRY, wait);
}

static void sales_done(viva_sync_sync *sync, const viva_done *done) {
    int64_t window = viva_sync_window_s(sync);
    sync->pass_cursor_utc = done->to_utc != 0 ? done->to_utc : sync->arg.to_utc;
    if ((sync->arg.flags & VIVA_ARG_LAST_WINDOW) != 0 || sync->pass_cursor_utc >= sync->pass_to_utc) {
        sync->pass_active = 0;
    }
    if (done->rows >= VIVA_SYNC_WINDOW_GROW_ROWS || window >= VIVA_SYNC_WINDOW_MAX_S) return;
    sync->window_s = (uint32_t)(window * 2 < VIVA_SYNC_WINDOW_MAX_S ? window * 2 : VIVA_SYNC_WINDOW_MAX_S);
}

static void account_done(viva_sync_sync *sync, const viva_done *done) {
    bool ended = done->answer == VIVA_ANSWER_END || (done->flags & VIVA_DONE_LIST_COMPLETE) != 0;
    sync->account_off = 0;
    sync->token_retaken = 0;
    if (!ended && sync->account_page < VIVA_SYNC_ACCOUNT_PAGES_MAX) {
        sync->account_page++;
        return;
    }
    sync->account_active = 0;
    viva_sync_set_count(sync, VIVA_SYNC_COUNT_ACCOUNT, VIVA_SYNC_ACCOUNT_S);
}

static void succeed(viva_sync_sync *sync, uint16_t operation, const viva_done *done) {
    sync->fail_streak = 0;
    sync->limited_streak = 0;
    sync->failing = 0;
    sync->failing_age_s = 0;
    sync->night_known = 0;
    sync->not_configured = 0;
    sync->skipped = viva_sync_add(sync->skipped, done->skipped);
    if (operation == VIVA_OP_SALES) sales_done(sync, done);
    if (operation == VIVA_OP_WALLETS) viva_sync_set_count(sync, VIVA_SYNC_COUNT_WALLETS, VIVA_SYNC_WALLETS_S);
    if (operation == VIVA_OP_BENEFICIARIES) {
        viva_sync_set_count(sync, VIVA_SYNC_COUNT_BENEFICIARIES, VIVA_SYNC_BENEFICIARIES_S);
    }
    if (operation == VIVA_OP_ACCOUNT_TXNS) account_done(sync, done);
}

static void mark_not_configured(viva_sync_sync *sync) {
    sync->not_configured = 1;
    sync->last_outcome = OUTCALL_OUTCOME_NOT_CONFIGURED;
    viva_sync_set_count(sync, VIVA_SYNC_COUNT_CONFIG, VIVA_SYNC_CONFIG_RETRY_S);
}

static void turn_account_off(viva_sync_sync *sync) {
    sync->account_off = 1;
    sync->account_active = 0;
    viva_sync_set_count(sync, VIVA_SYNC_COUNT_ACCOUNT_OFF, VIVA_SYNC_ACCOUNT_OFF_S);
}

static void halve_window(viva_sync_sync *sync) {
    int64_t half = viva_sync_window_s(sync) / 2;
    sync->window_s = (uint32_t)(half > VIVA_SYNC_WINDOW_MIN_S ? half : VIVA_SYNC_WINDOW_MIN_S);
}

static void token_end(viva_sync_sync *sync, const ev_head *head, const viva_ended *ended) {
    viva_done_token token;
    memcpy(&token, ended->done, sizeof token);
    if (viva_sync_outcome_of(ended->outcome) == OUTCALL_OUTCOME_OK && viva_done_token_valid(&token)) {
        viva_sync_set_count(sync, VIVA_SYNC_COUNT_TOKEN, token.expires_in_s);
        return;
    }
    viva_sync_set_count(sync, VIVA_SYNC_COUNT_TOKEN, 0);
    fail(sync, head, ended);
}

static void retake_token(viva_sync_sync *sync) {
    viva_sync_set_count(sync, VIVA_SYNC_COUNT_TOKEN, 0);
    if (sync->token_retaken == 0) {
        sync->token_retaken = 1;
        return;
    }
    turn_account_off(sync);
}

static bool too_large(const viva_sync_sync *sync, uint16_t operation, uint8_t outcome) {
    if (operation != VIVA_OP_SALES || outcome != OUTCALL_OUTCOME_TOO_LARGE) return false;
    return viva_sync_window_s(sync) > VIVA_SYNC_WINDOW_MIN_S;
}

static void answer_end(viva_sync_sync *sync, const ev_head *head, uint16_t operation, const viva_ended *ended) {
    uint8_t outcome = viva_sync_outcome_of(ended->outcome);
    viva_done done;
    memcpy(&done, ended->done, sizeof done);
    if (too_large(sync, operation, outcome)) {
        halve_window(sync);
    } else if (outcome == OUTCALL_OUTCOME_OK) {
        succeed(sync, operation, &done);
    } else if (viva_ended_token_missing(ended)) {
        retake_token(sync);
    } else {
        if (operation == VIVA_OP_ACCOUNT_TXNS && ended->http_status == HTTP_UNAUTHORIZED) {
            viva_sync_set_count(sync, VIVA_SYNC_COUNT_TOKEN, 0);
        }
        fail(sync, head, ended);
    }
}

void viva_sync_end(viva_sync_sync *sync, const ev_head *head, uint16_t operation, const viva_ended *ended) {
    if (ended->note == VIVA_NOTE_NOT_CONFIGURED) {
        mark_not_configured(sync);
    } else if (ended->note == VIVA_NOTE_ACCOUNT_OFF) {
        turn_account_off(sync);
    } else if (operation == VIVA_OP_TOKEN) {
        token_end(sync, head, ended);
    } else {
        answer_end(sync, head, operation, ended);
    }
}
