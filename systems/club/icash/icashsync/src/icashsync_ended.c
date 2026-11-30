#include "systems/club/icash/icashsync/src/icashsync_internal.h"

static int64_t doubling_delay(int64_t base, uint8_t streak, int64_t cap) {
    int64_t delay = base << (streak > 0 ? streak - 1u : 0u);
    return delay < cap ? delay : cap;
}

static uint8_t next_streak(uint8_t streak) {
    return streak < ICASH_STREAK_MAX ? (uint8_t)(streak + 1u) : streak;
}

static void back_off_limited(icash_slice_t *s, uint16_t op, uint16_t retry_after_s, int64_t t) {
    int64_t wait = retry_after_s < ICASH_RETRY_AFTER_MAX_S ? retry_after_s : ICASH_RETRY_AFTER_MAX_S;
    if (op == ICASH_OP_RECEIPT) {
        int64_t window_end = s->detail_window_utc + ICASH_DETAIL_WINDOW_S;
        int64_t pause_end = t + ICASH_DETAIL_PAUSE_S;
        s->detail_pause_utc = wait > 0 ? t + wait : (window_end > pause_end ? window_end : pause_end);
        s->retry_at_utc = t + ICASH_LIMITED_BASE_S;
        return;
    }
    s->limited_streak = next_streak(s->limited_streak);
    s->retry_at_utc = t + (wait > 0 ? wait : doubling_delay(ICASH_LIMITED_BASE_S, s->limited_streak, ICASH_RETRY_CAP_S));
}

static bool add_may_have_landed(uint8_t outcome) {
    return outcome == CLUB_NET_TIMEOUT || outcome == CLUB_NET_UNREACHABLE || outcome == CLUB_NET_BAD_ANSWER ||
           outcome == CLUB_NET_TOO_LARGE;
}

static bool receipt_unreadable(uint8_t outcome) {
    return outcome == CLUB_NET_REFUSED || outcome == CLUB_NET_BAD_ANSWER || outcome == CLUB_NET_TOO_LARGE;
}

static bool group_list_unusable(uint8_t outcome) {
    return outcome == CLUB_NET_REFUSED || outcome == CLUB_NET_BAD_ANSWER || outcome == CLUB_NET_TOO_LARGE;
}

static bool add_outcome_unknown(uint8_t outcome, uint8_t note) {
    return add_may_have_landed(outcome) || note == ICASH_NOTE_GIVEN_UP;
}

static void enter_items(icash_slice_t *s) {
    s->pull_phase = ICASH_PHASE_ITEMS;
    s->pull_offset = 0;
    s->pull_prev = 0;
    s->pull_count = 0;
    s->pull_unsorted = s->sort_off;
}

static void count_head_attempt(icash_slice_t *s) {
    s->head_attempts++;
    if (s->head_attempts < ICASH_HEAD_ATTEMPTS_MAX) return;
    if (icash_queue_head(s) == s->arg.id) icash_queue_pop(s);
    icash_remember(s, s->arg.id, ICASH_FETCHED_SKIPPED);
    s->skipped = icash_add_saturating(s->skipped, 1);
    s->head_attempts = 0;
}

static void fail(icash_slice_t *s, uint16_t op, const icash_ended_t *ended, uint8_t outcome, int64_t t) {
    s->last_failure_utc = t;
    s->last_outcome = outcome;
    if (outcome == CLUB_NET_LIMITED) {
        back_off_limited(s, op, ended->retry_after_s, t);
        return;
    }
    s->fail_streak = next_streak(s->fail_streak);
    s->retry_at_utc = t + doubling_delay(ICASH_RETRY_BASE_S, s->fail_streak, ICASH_RETRY_CAP_S);
    if (op == ICASH_OP_ADD && add_outcome_unknown(outcome, ended->note)) {
        s->pull_before_push = 1;
        s->pull_wanted = 1;
    }
    if (op == ICASH_OP_GROUP_ADD && add_outcome_unknown(outcome, ended->note)) {
        s->groups_before_push = 1;
        s->pull_wanted = 1;
    }
    if (op == ICASH_OP_GROUPS && group_list_unusable(outcome)) enter_items(s);
    if (op == ICASH_OP_RECEIPT && receipt_unreadable(outcome)) count_head_attempt(s);
}

static void finish_pull(icash_slice_t *s, int64_t t) {
    s->pull_active = 0;
    s->pull_done_utc = t;
    s->pull_before_push = 0;
}

static void items_done(icash_slice_t *s, const icash_done_t *done, int64_t t) {
    if ((done->flags & ICASH_DONE_END) != 0) {
        finish_pull(s, t);
        return;
    }
    s->pull_offset += done->rows;
    s->pull_prev = done->last_id;
    s->pull_count = icash_add_saturating(s->pull_count, done->put);
    if ((done->flags & ICASH_DONE_UNSORTED) != 0) s->pull_unsorted = 1;
    if (s->pull_offset >= (uint32_t)ICASH_PULL_PAGES_MAX * ICASH_PAGE_ROWS) finish_pull(s, t);
}

static bool group_list_concluded(const icash_slice_t *s, const icash_done_t *done) {
    uint64_t seen = (uint64_t)s->pull_offset + done->rows;
    return (uint64_t)s->pull_count + done->put > 0 && done->total > 0 && seen == done->total;
}

static void groups_done(icash_slice_t *s, const icash_done_t *done) {
    if ((done->flags & ICASH_DONE_END) != 0) {
        if (group_list_concluded(s, done)) {
            s->groups_listed = 1;
            s->groups_before_push = 0;
        }
        enter_items(s);
        return;
    }
    s->pull_offset += done->rows;
    s->pull_prev = done->last_id;
    s->pull_count = icash_add_saturating(s->pull_count, done->put);
    if ((done->flags & ICASH_DONE_UNSORTED) != 0) s->pull_unsorted = 1;
    if (s->pull_offset >= (uint32_t)ICASH_GROUP_PAGES_MAX * ICASH_PAGE_ROWS) enter_items(s);
}

static void completed_done(icash_slice_t *s, const icash_done_t *done) {
    if (done->newest_utc > s->newest_utc) s->newest_utc = done->newest_utc;
    if (s->arg.mark_utc > 0 && s->mark_utc <= s->arg.mark_utc) s->mark_utc = 0;
    if ((done->flags & ICASH_DONE_END) != 0) {
        int64_t listed_up_to = s->pass_started_utc - ICASH_COMPLETE_LAG_S;
        s->pass_active = 0;
        if (s->pass_overflow == 0 && listed_up_to > s->mark_utc) s->mark_utc = listed_up_to;
        return;
    }
    s->pass_offset += done->rows;
    if (s->pass_offset >= (uint32_t)ICASH_PASS_PAGES_MAX * ICASH_PAGE_ROWS) s->pass_active = 0;
}

static void deleted_done(icash_slice_t *s, const icash_done_t *done) {
    if ((done->flags & ICASH_DONE_END) != 0) {
        s->deleted_active = 0;
        return;
    }
    s->deleted_offset += done->rows;
    if (s->deleted_offset >= (uint32_t)ICASH_SIDE_PAGES_MAX * ICASH_PAGE_ROWS) s->deleted_active = 0;
}

static void open_done(icash_slice_t *s, const icash_done_t *done) {
    if ((done->flags & ICASH_DONE_END) != 0) {
        s->open_active = 0;
        return;
    }
    s->open_offset += done->rows;
    s->open_prev = done->last_id;
    if ((done->flags & ICASH_DONE_UNSORTED) != 0) s->open_unsorted = 1;
    if (s->open_offset >= (uint32_t)ICASH_SIDE_PAGES_MAX * ICASH_PAGE_ROWS) s->open_active = 0;
}

static void receipt_done(icash_slice_t *s, const icash_done_t *done) {
    if (icash_queue_len(s) > 0 && icash_queue_head(s) == s->arg.id) icash_queue_pop(s);
    icash_remember(s, s->arg.id, done->status);
    s->head_attempts = 0;
}

static void succeed(icash_slice_t *s, uint16_t op, const icash_done_t *done, int64_t t) {
    s->last_ok_utc = t;
    s->fail_streak = 0;
    s->limited_streak = 0;
    s->not_configured = 0;
    s->relogins = 0;
    s->skipped = icash_add_saturating(s->skipped, done->skipped);
    if (op == ICASH_OP_GROUPS) groups_done(s, done);
    if (op == ICASH_OP_ITEMS) items_done(s, done, t);
    if (op == ICASH_OP_COMPLETED) completed_done(s, done);
    if (op == ICASH_OP_DELETED) deleted_done(s, done);
    if (op == ICASH_OP_OPEN) open_done(s, done);
    if (op == ICASH_OP_RECEIPT) receipt_done(s, done);
    if (icash_is_write(op)) s->pull_wanted = 1;
}

static void count_relogin(icash_slice_t *s, uint16_t op, const icash_ended_t *ended, int64_t t) {
    s->relogins++;
    if (s->relogins <= ICASH_RELOGINS_MAX) return;
    s->relogins = 0;
    fail(s, op, ended, CLUB_NET_UNAUTHORIZED, t);
}

static void restart_unsorted(icash_slice_t *s) {
    s->sort_off = 1;
    s->pull_unsorted = 1;
    s->pull_offset = 0;
    s->pull_prev = 0;
    s->pull_count = 0;
}

static void mark_not_configured(icash_slice_t *s, int64_t t) {
    s->not_configured = 1;
    s->config_retry_utc = t + ICASH_CONFIG_RETRY_S;
    s->last_failure_utc = t;
    s->last_outcome = CLUB_NET_NOT_CONFIGURED;
}

static void stale_push(icash_slice_t *s, uint16_t op) {
    if (!icash_is_group_write(op)) return;
    s->groups_before_push = 1;
    s->pull_wanted = 1;
}

static void apply_end(icash_slice_t *s, uint16_t op, const icash_ended_t *ended, int64_t t) {
    uint8_t answer = ended->done.answer;
    if (ended->note == ICASH_NOTE_NOT_CONFIGURED) {
        mark_not_configured(s, t);
    } else if (ended->note == ICASH_NOTE_STALE) {
        stale_push(s, op);
    } else if (answer == ICASH_ANSWER_LOGGED_IN || answer == ICASH_ANSWER_SESSION_LOST) {
        count_relogin(s, op, ended, t);
    } else if (answer == ICASH_ANSWER_SORT_REFUSED) {
        restart_unsorted(s);
    } else if (answer == ICASH_ANSWER_CHANGE_REFUSED) {
        s->last_failure_utc = t;
        s->last_outcome = CLUB_NET_REFUSED;
        s->pull_wanted = 1;
    } else if (ended->outcome == CLUB_NET_OK) {
        succeed(s, op, &ended->done, t);
    } else {
        fail(s, op, ended, ended->outcome, t);
    }
}

void icash_fold_ended(icash_slice_t *s, const ev_t *event) {
    icash_ended_t ended;
    uint16_t op = s->op;
    if (!ev_get(event, icash_type(ICASH_ENDED), &ended, sizeof ended)) return;
    if (op == ICASH_OP_NONE || ended.call != s->call) return;
    s->op = ICASH_OP_NONE;
    apply_end(s, op, &ended, ended.now_utc != 0 ? ended.now_utc : s->started_utc);
}
