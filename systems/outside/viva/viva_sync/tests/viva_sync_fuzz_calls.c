#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_fuzz.h"

enum { MICROS = 1000000, UNAUTHORIZED = 401, STREAK_TOP = 8, HALF_MIN = 1800, WINDOW_TOP = 86400, OFFSET = 7200 };

static viva_sync_sync expected;

static bool bit(const viva_sync_sync *sync, uint32_t count) {
    return ((uint32_t)sync->fresh >> count) & 1u;
}

static void book_model(uint32_t call, uint16_t operation) {
    uint32_t chosen = VIVA_SYNC_ASKED_CAP;
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP && chosen == VIVA_SYNC_ASKED_CAP; slot++) {
        if (expected.asked[slot].used == 0) chosen = slot;
    }
    if (chosen == VIVA_SYNC_ASKED_CAP) chosen = call % VIVA_SYNC_ASKED_CAP;
    memset(&expected.asked[chosen], 0, sizeof expected.asked[chosen]);
    expected.asked[chosen].call = call;
    expected.asked[chosen].operation = operation;
    expected.asked[chosen].used = 1;
}

static void plain(uint32_t count, uint32_t seconds) {
    expected.left_s[count] = seconds;
    expected.fresh = (uint16_t)(expected.fresh & ~(1u << count));
}

static void begin_model(uint16_t operation, const viva_arg *arg) {
    if (operation == VIVA_OP_SALES && (arg->flags & VIVA_ARG_FIRST_WINDOW) != 0) {
        expected.pass_active = ((arg->flags & VIVA_ARG_LAST_WINDOW) != 0 && arg->from_utc == 0) ? 0 : 1;
        expected.pass_wanted = 0;
        expected.pass_started_utc = arg->now_utc;
        expected.pass_from_utc = expected.pass_cursor_utc = arg->from_utc;
        expected.pass_to_utc = arg->pass_to_utc;
        plain(VIVA_SYNC_COUNT_PASS_RUNNING, VIVA_SYNC_RUNNING_S);
        plain(VIVA_SYNC_COUNT_PASS_IDLE, VIVA_SYNC_IDLE_S);
    }
    if (operation == VIVA_OP_ACCOUNT_TXNS && arg->page == 1) {
        expected.account_active = 1;
        expected.account_wanted = 0;
        expected.account_from_utc = arg->from_utc;
        expected.account_page = 1;
    }
    if (operation == VIVA_OP_WALLETS) expected.wallets_wanted = 0;
    if (operation == VIVA_OP_BENEFICIARIES) expected.beneficiaries_wanted = 0;
}

static bool started_holds(const viva_sync_sync *before, const viva_sync_sync *after, const unsigned char *payload) {
    viva_started started;
    memcpy(&started, payload, sizeof started);
    viva_arg arg;
    expected = *before;
    if (!fuzz_known(before->operation) && fuzz_known(started.operation) && started.call == fuzz_next(before->call)) {
        memcpy(&arg, started.arg, sizeof arg);
        expected.call = started.call;
        expected.operation = started.operation;
        expected.arg = arg;
        plain(VIVA_SYNC_COUNT_CALL, VIVA_SYNC_GIVE_UP_S);
        plain(VIVA_SYNC_COUNT_SPACING, VIVA_SYNC_SPACING_S);
        book_model(started.call, started.operation);
        begin_model(started.operation, &arg);
    }
    return memcmp(&expected, after, sizeof expected) == 0;
}

static bool kept_apart(const viva_sync_sync *before, const viva_sync_sync *after) {
    return after->operation == 0 && after->left_s[VIVA_SYNC_COUNT_CALL] == 0 && after->call == before->call &&
           memcmp(after->asked, before->asked, sizeof after->asked) == 0 &&
           memcmp(after->pending, before->pending, sizeof after->pending) == 0 &&
           memcmp(after->raised, before->raised, sizeof after->raised) == 0 && after->n_raised == before->n_raised;
}

static uint8_t outcome_model(uint8_t outcome) {
    return outcome > OUTCALL_OUTCOME_LOST ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : outcome;
}

static uint32_t doubled(uint32_t base, uint8_t streak) {
    uint32_t shift = streak > 1u ? streak - 1u : 0u;
    uint32_t value = base << shift;
    return value < VIVA_SYNC_RETRY_CAP_S ? value : (uint32_t)VIVA_SYNC_RETRY_CAP_S;
}

static uint8_t streak_up(uint8_t streak) {
    return streak < STREAK_TOP ? (uint8_t)(streak + 1u) : (uint8_t)STREAK_TOP;
}

static bool night_holds(const viva_sync_sync *before, const viva_sync_sync *after, int64_t time_us) {
    bool fresh_episode = before->failing == 0;
    bool night_set = (fresh_episode || before->night_known == 0) && time_us >= MICROS;
    if (!night_set) return after->night_known == (fresh_episode ? 0 : before->night_known);
    return after->night_known == 1 && after->failing_night == eutime_night(time_us / MICROS, OFFSET);
}

static bool episode_holds(const viva_sync_sync *before, const viva_sync_sync *after, int64_t time_us) {
    if (before->failing != 0) return after->failing == before->failing && night_holds(before, after, time_us);
    if (after->failing != 1 || after->failing_age_s != 0 || !bit(after, VIVA_SYNC_COUNTS)) return false;
    return night_holds(before, after, time_us);
}

static bool limited_holds(const viva_sync_sync *before, const viva_sync_sync *after, const viva_ended *ended) {
    uint32_t wait = ended->retry_after_s < 3600u ? ended->retry_after_s : 3600u;
    if (after->limited_streak != streak_up(before->limited_streak)) return false;
    if (wait == 0) wait = doubled(VIVA_SYNC_LIMITED_BASE_S, after->limited_streak);
    return after->left_s[VIVA_SYNC_COUNT_RETRY] == wait;
}

static bool fail_holds(const viva_sync_sync *before, const viva_sync_sync *after, const viva_ended *ended,
                       int64_t time_us) {
    uint8_t outcome = outcome_model(ended->outcome);
    uint8_t streak = streak_up(before->fail_streak);
    if (!episode_holds(before, after, time_us) || after->last_outcome != outcome) return false;
    if (!bit(after, VIVA_SYNC_COUNT_RETRY)) return false;
    if (outcome == OUTCALL_OUTCOME_LIMITED) return limited_holds(before, after, ended);
    return after->fail_streak == streak && after->left_s[VIVA_SYNC_COUNT_RETRY] == doubled(VIVA_SYNC_RETRY_BASE_S, streak);
}

static int64_t clamped(uint32_t window) {
    if (window == 0 || window > WINDOW_TOP) return WINDOW_TOP;
    return window < HALF_MIN ? HALF_MIN : window;
}

static bool cleared(const viva_sync_sync *before, const viva_sync_sync *after, const viva_done *done) {
    uint32_t skipped = UINT32_MAX - before->skipped < done->skipped ? UINT32_MAX : before->skipped + done->skipped;
    if (after->fail_streak != 0 || after->limited_streak != 0 || after->failing != 0) return false;
    return after->failing_age_s == 0 && after->not_configured == 0 && after->skipped == skipped;
}

static bool account_holds(const viva_sync_sync *before, const viva_sync_sync *after) {
    if (after->account_off != 0 || after->token_retaken != 0) return false;
    if (after->account_page == before->account_page + 1u) return before->account_page < VIVA_SYNC_ACCOUNT_PAGES_MAX;
    return after->account_active == 0 && after->left_s[VIVA_SYNC_COUNT_ACCOUNT] == VIVA_SYNC_ACCOUNT_S;
}

static bool success_holds(const viva_sync_sync *before, const viva_sync_sync *after, uint16_t operation,
                          const viva_done *done) {
    if (!cleared(before, after, done)) return false;
    if (operation == VIVA_OP_SALES) return after->pass_cursor_utc == (done->to_utc != 0 ? done->to_utc : before->arg.to_utc);
    if (operation == VIVA_OP_WALLETS) return after->left_s[VIVA_SYNC_COUNT_WALLETS] == VIVA_SYNC_WALLETS_S;
    if (operation == VIVA_OP_BENEFICIARIES) return after->left_s[VIVA_SYNC_COUNT_BENEFICIARIES] == VIVA_SYNC_BENEFICIARIES_S;
    return account_holds(before, after);
}

static bool token_holds(const viva_sync_sync *after, const viva_sync_sync *before, const viva_ended *ended,
                        int64_t time_us) {
    viva_done_token token;
    memcpy(&token, ended->done, sizeof token);
    if (!bit(after, VIVA_SYNC_COUNT_TOKEN)) return false;
    if (outcome_model(ended->outcome) == OUTCALL_OUTCOME_OK && viva_done_token_valid(&token)) {
        return after->left_s[VIVA_SYNC_COUNT_TOKEN] == token.expires_in_s;
    }
    return after->left_s[VIVA_SYNC_COUNT_TOKEN] == 0 && fail_holds(before, after, ended, time_us);
}

static bool halved(const viva_sync_sync *before, const viva_sync_sync *after) {
    int64_t half = clamped(before->window_s) / 2;
    return after->window_s == (uint32_t)(half > HALF_MIN ? half : HALF_MIN);
}

static bool token_dropped(const viva_sync_sync *before, const viva_sync_sync *after, const viva_ended *ended) {
    if (before->operation != VIVA_OP_ACCOUNT_TXNS || ended->http_status != UNAUTHORIZED) {
        return after->left_s[VIVA_SYNC_COUNT_TOKEN] == before->left_s[VIVA_SYNC_COUNT_TOKEN] &&
               bit(after, VIVA_SYNC_COUNT_TOKEN) == bit(before, VIVA_SYNC_COUNT_TOKEN);
    }
    return after->left_s[VIVA_SYNC_COUNT_TOKEN] == 0 && bit(after, VIVA_SYNC_COUNT_TOKEN);
}

static bool noted_holds(const viva_sync_sync *after, uint8_t note) {
    if (note == VIVA_NOTE_NOT_CONFIGURED) {
        return after->not_configured == 1 && after->last_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED &&
               after->left_s[VIVA_SYNC_COUNT_CONFIG] == VIVA_SYNC_CONFIG_RETRY_S && bit(after, VIVA_SYNC_COUNT_CONFIG);
    }
    return after->account_off == 1 && after->account_active == 0 &&
           after->left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF] == VIVA_SYNC_ACCOUNT_OFF_S && bit(after, VIVA_SYNC_COUNT_ACCOUNT_OFF);
}

static bool refused_form(const viva_ended *ended) {
    static const viva_ended blank;
    uint8_t outcome = outcome_model(ended->outcome);
    if (ended->note != VIVA_NOTE_NONE) return false;
    if (outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) return true;
    return outcome == OUTCALL_OUTCOME_REFUSED && ended->http_status == 0 &&
           memcmp(ended->done, blank.done, sizeof blank.done) == 0;
}

static bool retake_holds(const viva_sync_sync *before, const viva_sync_sync *after) {
    uint8_t retaken = before->token_retaken != 0 ? before->token_retaken : 1u;
    if (after->left_s[VIVA_SYNC_COUNT_TOKEN] != 0 || !bit(after, VIVA_SYNC_COUNT_TOKEN)) return false;
    if (after->token_retaken != retaken || after->fail_streak != before->fail_streak || after->failing != before->failing) {
        return false;
    }
    if (after->left_s[VIVA_SYNC_COUNT_RETRY] != before->left_s[VIVA_SYNC_COUNT_RETRY]) return false;
    if (before->token_retaken != 0) return noted_holds(after, VIVA_NOTE_ACCOUNT_OFF);
    return after->account_off == before->account_off && after->account_active == before->account_active;
}

static bool answer_holds(const viva_sync_sync *before, const viva_sync_sync *after, const viva_ended *ended,
                         int64_t time_us) {
    uint16_t operation = before->operation;
    uint8_t outcome = outcome_model(ended->outcome);
    viva_done done;
    memcpy(&done, ended->done, sizeof done);
    if (operation == VIVA_OP_TOKEN) return token_holds(after, before, ended, time_us);
    if (operation == VIVA_OP_SALES && outcome == OUTCALL_OUTCOME_TOO_LARGE && clamped(before->window_s) > HALF_MIN) {
        return halved(before, after);
    }
    if (outcome == OUTCALL_OUTCOME_OK) return success_holds(before, after, operation, &done);
    if (operation == VIVA_OP_ACCOUNT_TXNS && refused_form(ended)) return retake_holds(before, after);
    return token_dropped(before, after, ended) && fail_holds(before, after, ended, time_us);
}

static bool ended_holds(const viva_sync_sync *before, const viva_sync_sync *after, const unsigned char *payload,
                        int64_t time_us) {
    viva_ended ended;
    memcpy(&ended, payload, sizeof ended);
    if (!fuzz_known(before->operation) || ended.call != before->call || ended.operation != before->operation) {
        return memcmp(before, after, sizeof *before) == 0;
    }
    if (!kept_apart(before, after)) return false;
    if (ended.note == VIVA_NOTE_NOT_CONFIGURED || ended.note == VIVA_NOTE_ACCOUNT_OFF) {
        return noted_holds(after, ended.note);
    }
    return answer_holds(before, after, &ended, time_us);
}

bool fuzz_calls_hold(const viva_sync_sync *before, const viva_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record) {
    if (entry == &viva_started_entry) return started_holds(before, after, record->payload);
    if (entry == &viva_ended_entry) {
        return ended_holds(before, after, record->payload, record->time_us);
    }
    return memcmp(before, after, sizeof *before) == 0;
}
