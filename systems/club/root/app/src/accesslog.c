#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/root/app/src/internal.h"

static const char *const k_problems[] = {
    [APP_ACCESS_FINE] = "the access check is configured",
    [APP_ACCESS_NO_ISSUER] = "the credentials file lacks ACCESS_ISSUER",
    [APP_ACCESS_NO_AUDIENCE] = "the credentials file lacks ACCESS_AUDIENCE",
    [APP_ACCESS_BAD_MODE] = "ACCESS_MODE must be log or enforce",
    [APP_ACCESS_BAD_ISSUER] = "ACCESS_ISSUER must be https:// followed by a host name",
    [APP_ACCESS_BAD_AUDIENCE] = "ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters",
    [APP_ACCESS_NOT_REGISTERED] = "the access adapter is not registered",
    [APP_ACCESS_BAD_READER] = "ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters",
};

static const char *const k_outcome_words[] = {
    [CLUB_NET_REFUSED] = "refused by the outside system",
    [CLUB_NET_UNREACHABLE] = "could not reach the outside system",
    [CLUB_NET_TIMEOUT] = "timed out",
    [CLUB_NET_BAD_ANSWER] = "the answer could not be read",
    [CLUB_NET_TOO_LARGE] = "the answer was too large",
    [CLUB_NET_UNAUTHORIZED] = "the credentials were refused",
    [CLUB_NET_LIMITED] = "the outside system asked to slow down",
    [CLUB_NET_NOT_CONFIGURED] = "not configured",
};

const char *app_access_problem_text(app_access_problem_t problem) {
    size_t count = sizeof k_problems / sizeof k_problems[0];
    return (size_t)problem < count ? k_problems[problem] : "the access check is not configured";
}

void app_use_clocks(app_t *a, ports_clock_t mono, ports_wall_t wall) {
    if (a != NULL) {
        a->mono_ = mono;
        a->wall_ = wall;
    }
}

void app_use_log(app_t *a, app_log_t log) {
    if (a != NULL) {
        a->log_ = log;
    }
}

static uint64_t mono_now(const app_t *a) {
    return a->mono_.ops == NULL || a->mono_.ops->now_ms == NULL ? 0u : a->mono_.ops->now_ms(a->mono_.ctx);
}

static bool may_log(app_t *a) {
    uint64_t now = mono_now(a);
    if (a->access_lines_ == 0 || now < a->access_window_ms_ ||
        now - a->access_window_ms_ >= APP_ACCESS_LOG_WINDOW_MS) {
        a->access_window_ms_ = now;
        a->access_lines_ = 0;
    }
    if (a->access_lines_ >= APP_ACCESS_LOG_LINES) {
        a->access_suppressed_ += a->access_suppressed_ < UINT32_MAX ? 1u : 0u;
        return false;
    }
    a->access_lines_++;
    return true;
}

static void say(app_t *a, core_buf_t *line) {
    if (!core_buf_overflow(line) && a->log_.line != NULL) {
        a->log_.line(a->log_.ctx, core_buf_str(line));
    }
    memset(a->access_line_, 0, sizeof a->access_line_);
}

static void put_text(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

static void put_i64(core_buf_t *line, int64_t value) {
    if (value < 0) {
        core_buf_put_char(line, '-');
        core_buf_put_u64(line, (uint64_t)0 - (uint64_t)value);
        return;
    }
    core_buf_put_u64(line, (uint64_t)value);
}

static void put_exp_in(core_buf_t *line, const app_t *a) {
    const tokencheck_result_t *result = &a->result_;
    bool read = (result->times & TOKENCHECK_HAS_EXP) != 0;
    bool fits = result->exp_utc >= INT64_MIN / 2 && result->exp_utc <= INT64_MAX / 2;
    put_text(line, " exp_in=");
    if (read && fits) {
        put_i64(line, result->exp_utc - a->now_utc_);
    } else {
        core_buf_put_char(line, '-');
    }
}

static const char *identity_words(tokencheck_verdict_t verdict, const tokencheck_result_t *result) {
    if (verdict != TOKENCHECK_OK) {
        return " email=no suppressed=";
    }
    if (result->identity == TOKENCHECK_IDENTITY_SERVICE) {
        return " email=no service=yes suppressed=";
    }
    return result->identity == TOKENCHECK_IDENTITY_EMAIL ? " email=yes suppressed=" : " email=no suppressed=";
}

void app_access_log_request(app_t *a, tokencheck_verdict_t verdict) {
    core_buf_t line;
    if (!may_log(a) || !core_buf_init(&line, a->access_line_, sizeof a->access_line_)) {
        return;
    }
    put_text(&line, a->access_mode_ == APP_ACCESS_LOG ? "clubd: access log verdict=" : "clubd: access enforce verdict=");
    put_text(&line, tokencheck_word(verdict));
    put_text(&line, " kid=");
    if (a->result_.kid_len > 0) {
        core_buf_put_str(&line, (core_str_t){a->result_.kid, a->result_.kid_len});
    } else {
        core_buf_put_char(&line, '-');
    }
    put_exp_in(&line, a);
    put_text(&line, identity_words(verdict, &a->result_));
    core_buf_put_u64(&line, a->access_suppressed_);
    a->access_suppressed_ = 0;
    say(a, &line);
}

static void put_outcome(core_buf_t *line, uint8_t outcome) {
    size_t count = sizeof k_outcome_words / sizeof k_outcome_words[0];
    if (outcome == CLUB_NET_OK) {
        put_text(line, "ok");
        return;
    }
    put_text(line, "failed: ");
    if (outcome < count && k_outcome_words[outcome] != NULL) {
        put_text(line, k_outcome_words[outcome]);
        return;
    }
    put_text(line, "unknown outcome ");
    core_buf_put_u64(line, outcome);
}

static void put_kids(core_buf_t *line, const keywire_store_t *keys, bool ok) {
    put_text(line, " kids=");
    if (!ok || keys == NULL || keys->n_keys == 0 || keys->n_keys > KEYWIRE_KEYS_CAP) {
        core_buf_put_char(line, '-');
        return;
    }
    for (uint32_t slot = 0; slot < keys->n_keys; slot++) {
        if (slot > 0) {
            core_buf_put_char(line, ',');
        }
        core_buf_put_str(line, (core_str_t){keys->key[slot].kid, keys->key[slot].kid_len});
    }
}

void app_access_log_keys(app_t *a, const club_net_done_t *done) {
    keywire_done_t parsed;
    core_buf_t line;
    if (!core_buf_init(&line, a->access_line_, sizeof a->access_line_)) {
        return;
    }
    memcpy(&parsed, done->arg, sizeof parsed);
    put_text(&line, "clubd: access keys ");
    put_outcome(&line, done->outcome);
    put_text(&line, " http=");
    core_buf_put_u64(&line, done->http_status);
    put_text(&line, " keys=");
    core_buf_put_u64(&line, parsed.n_keys);
    put_text(&line, " skipped=");
    core_buf_put_u64(&line, parsed.n_skipped);
    put_text(&line, " dropped=");
    core_buf_put_u64(&line, parsed.n_dropped);
    put_kids(&line, a->access_keys_, done->outcome == CLUB_NET_OK);
    say(a, &line);
}
