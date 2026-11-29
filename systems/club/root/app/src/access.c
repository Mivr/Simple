#include <string.h>

#include "lib/fmt/httpsrv/httpsrv.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/root/app/src/internal.h"
#include "systems/club/root/app/src/registry.h"

static const char k_token_header[] = "Cf-Access-Jwt-Assertion";
static const char k_mode_key[] = "ACCESS_MODE";
static const char k_issuer_key[] = "ACCESS_ISSUER";
static const char k_audience_key[] = "ACCESS_AUDIENCE";
static const char k_mode_log[] = "log";
static const char k_mode_enforce[] = "enforce";
static const char k_cannot_check[] = "Refused: the server cannot check sign-ins right now. Try again in a minute.";
static const char k_expired[] = "Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.";
static const char k_no_email[] = "Refused: the sign-in carries no usable email address.";

static core_str_t value_of(app_t *a, const char *key, size_t key_len) {
    club_config_t config = app_config(a);
    return config.get(config.ctx, (core_str_t){key, key_len});
}

static bool mode_of(core_str_t mode, app_access_mode_t *out) {
    if (mode.ptr == NULL || core_str_eq(mode, (core_str_t){k_mode_enforce, sizeof k_mode_enforce - 1u})) {
        *out = APP_ACCESS_ENFORCE;
        return true;
    }
    *out = APP_ACCESS_LOG;
    return core_str_eq(mode, (core_str_t){k_mode_log, sizeof k_mode_log - 1u});
}

static core_str_t keep(char *dst, size_t cap, core_str_t value) {
    memset(dst, 0, cap);
    memcpy(dst, value.ptr, value.len);
    return (core_str_t){dst, value.len};
}

static bool registered(app_t *a) {
    bool module = false;
    a->access_keys_ = NULL;
    for (size_t slot = 0; slot < app_n_modules; slot++) {
        module = module || app_modules[slot] == &keysync_module;
    }
    for (size_t slot = 0; slot < app_n_adapters && slot < APP_ADAPTERS_MAX; slot++) {
        if (app_is_access(app_adapters[slot])) {
            a->access_keys_ = keywire_store(app_session(a, slot));
        }
    }
    return module && a->access_keys_ != NULL;
}

static app_access_problem_t configure(app_t *a) {
    core_str_t mode = value_of(a, k_mode_key, sizeof k_mode_key - 1u);
    core_str_t issuer = value_of(a, k_issuer_key, sizeof k_issuer_key - 1u);
    core_str_t audience = value_of(a, k_audience_key, sizeof k_audience_key - 1u);
    core_str_t host = {NULL, 0};
    if (issuer.ptr == NULL) {
        return APP_ACCESS_NO_ISSUER;
    }
    if (audience.ptr == NULL) {
        return APP_ACCESS_NO_AUDIENCE;
    }
    if (!mode_of(mode, &a->access_mode_)) {
        return APP_ACCESS_BAD_MODE;
    }
    if (issuer.len > sizeof a->access_issuer_ || !keywire_issuer_host(issuer, &host)) {
        return APP_ACCESS_BAD_ISSUER;
    }
    a->access_config_.issuer = keep(a->access_issuer_, sizeof a->access_issuer_, issuer);
    if (audience.len > sizeof a->access_audience_) {
        return APP_ACCESS_BAD_AUDIENCE;
    }
    a->access_config_.audience = keep(a->access_audience_, sizeof a->access_audience_, audience);
    if (!tokencheck_config_ok(&a->access_config_)) {
        return APP_ACCESS_BAD_AUDIENCE;
    }
    return registered(a) ? APP_ACCESS_FINE : APP_ACCESS_NOT_REGISTERED;
}

app_rc_t app_open_access(app_t *a) {
    a->access_problem_ = configure(a);
    return a->access_problem_ == APP_ACCESS_FINE ? APP_OK : APP_E_ACCESS;
}

void app_access_start(app_t *a, int64_t now_utc) {
    ev_t command;
    if (a->access_started_ || a->dead_ || !keysync_make_wanted(&command, now_utc, KEYSYNC_REASON_START)) {
        return;
    }
    a->access_started_ = true;
    (void)app_run_plain(a, &command);
}

static tokencheck_verdict_t check(app_t *a, core_str_t token) {
    if (a->net_busy_ || a->access_keys_ == NULL) {
        memset(&a->result_, 0, sizeof a->result_);
        return TOKENCHECK_E_INTERNAL;
    }
    return tokencheck_run(token, a->access_keys_, a->now_utc_, &a->access_config_, a->check_, sizeof a->check_,
                          &a->result_);
}

static void trigger(app_t *a, tokencheck_verdict_t verdict) {
    keysync_reason_t reason =
        verdict == TOKENCHECK_E_NO_KEYS ? KEYSYNC_REASON_NO_KEYS : KEYSYNC_REASON_UNKNOWN_KEY;
    ev_t command;
    if ((verdict == TOKENCHECK_E_NO_KEYS || verdict == TOKENCHECK_E_KID_UNKNOWN) &&
        keysync_make_wanted(&command, a->now_utc_, reason)) {
        (void)app_run_plain(a, &command);
    }
}

static void take_checked_email(app_t *a) {
    size_t len = a->result_.email_len;
    if (len == 0 || len > APP_EMAIL_MAX) {
        a->access_refusal_ = k_no_email;
        return;
    }
    memcpy(a->email_, a->result_.email, len);
    a->email_[len] = '\0';
    a->n_email_ = len;
    a->has_email_ = true;
}

static bool admit_by_class(app_t *a, tokencheck_class_t class) {
    switch (class) {
    case TOKENCHECK_PASS:
        take_checked_email(a);
        return true;
    case TOKENCHECK_FORGED:
        return false;
    case TOKENCHECK_STALE:
        a->access_refusal_ = k_expired;
        return true;
    case TOKENCHECK_NO_EMAIL:
        a->access_refusal_ = k_no_email;
        return true;
    case TOKENCHECK_UNCHECKABLE:
        break;
    }
    a->access_refusal_ = k_cannot_check;
    return true;
}

static bool decide(app_t *a, core_str_t token, tokencheck_verdict_t verdict) {
    if (a->access_mode_ == APP_ACCESS_LOG) {
        app_take_unchecked_email(a, token);
        return true;
    }
    return admit_by_class(a, tokencheck_class(verdict));
}

bool app_check_caller(app_t *a) {
    core_str_t token = httpsrv_header(&a->req_, (core_str_t){k_token_header, sizeof k_token_header - 1u});
    tokencheck_verdict_t verdict;
    bool admitted;
    a->has_email_ = false;
    a->n_email_ = 0;
    a->access_refusal_ = NULL;
    if (token.ptr == NULL) {
        return true;
    }
    verdict = check(a, token);
    trigger(a, verdict);
    app_access_log_request(a, verdict);
    admitted = decide(a, token, verdict);
    memset(&a->result_, 0, sizeof a->result_);
    return admitted;
}

void app_access_reset(app_t *a) {
    a->access_started_ = false;
    a->access_keys_ = NULL;
    a->access_refusal_ = NULL;
    a->access_problem_ = APP_ACCESS_FINE;
    a->access_mode_ = APP_ACCESS_ENFORCE;
    a->access_lines_ = 0;
    a->access_suppressed_ = 0;
    a->access_window_ms_ = 0;
    memset(&a->access_config_, 0, sizeof a->access_config_);
    memset(&a->result_, 0, sizeof a->result_);
}

bool app_is_access(const club_adapter_t *adapter) {
    return adapter == &access_adapter;
}

app_access_problem_t app_access_problem(const app_t *a) {
    return a == NULL ? APP_ACCESS_FINE : a->access_problem_;
}

app_access_mode_t app_access_mode(const app_t *a) {
    return a == NULL ? APP_ACCESS_ENFORCE : a->access_mode_;
}
