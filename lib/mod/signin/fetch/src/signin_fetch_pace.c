#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/src/signin_fetch_rules.h"

static const char https_prefix[] = "https://";

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t smaller(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t signin_pace_backoff_s(uint8_t failures) {
    uint32_t wait = SIGNIN_PACE_BACKOFF_FIRST_S;
    if (failures == 0u) return 0;
    for (uint8_t doubled = 1; doubled < failures && wait < SIGNIN_PACE_BACKOFF_MAX_S; doubled++) wait *= 2u;
    return smaller(wait, SIGNIN_PACE_BACKOFF_MAX_S);
}

uint32_t signin_pace_wait_s(const signin_pace *pace) {
    if (pace->failures == 0u) return 0;
    return larger(signin_pace_backoff_s(pace->failures), smaller(pace->retry_after_s, SIGNIN_RETRY_AFTER_MAX));
}

static bool keys_are_old(const signin_pace *pace, const signin_pace_ages *ages) {
    return pace->fetches == 0u || ages->ok_age_s >= SIGNIN_PACE_PERIOD_S;
}

bool signin_pace_due(const signin_pace *pace, const signin_pace_ages *ages) {
    if (pace->asked != 0u) return true;
    if (pace->failures == 0u) return keys_are_old(pace, ages);
    return ages->start_age_s >= signin_pace_wait_s(pace);
}

bool signin_pace_may_trigger(const signin_pace *pace, const signin_pace_ages *ages) {
    return pace->last_call == 0u || ages->start_age_s >= larger(SIGNIN_PACE_TRIGGER_GAP_S, signin_pace_wait_s(pace));
}

static uint32_t clamped(uint64_t value) {
    return value >= UINT32_MAX ? UINT32_MAX : (uint32_t)value;
}

uint32_t signin_pace_second_of(int64_t time_us) {
    if (time_us <= 0) return 0;
    return clamped((uint64_t)time_us / SIGNIN_PACE_US_PER_S);
}

static uint32_t since(uint32_t from_s, uint32_t lag_s, uint32_t counted, uint32_t now_s) {
    if (from_s == 0u || now_s <= from_s || now_s - from_s <= lag_s) return counted;
    return larger(counted, now_s - from_s - lag_s);
}

static uint32_t start_lag(const signin_pace *pace) {
    return pace->reason != SIGNIN_SCHEDULE && pace->reason != SIGNIN_MANUAL ? 1u : 0u;
}

signin_pace_ages signin_pace_counted(const signin_pace *pace) {
    signin_pace_ages ages = {.start_age_s = pace->start_age_s, .ok_age_s = pace->ok_age_s};
    return ages;
}

signin_pace_ages signin_pace_ages_at(const signin_pace *pace, int64_t time_us) {
    uint32_t now_s = signin_pace_second_of(time_us);
    signin_pace_ages ages = {.start_age_s = since(pace->start_s, start_lag(pace), pace->start_age_s, now_s),
                             .ok_age_s = since(pace->ok_s, 1u, pace->ok_age_s, now_s)};
    return ages;
}

uint32_t signin_pace_age_after(uint32_t age_s, uint32_t missed) {
    return clamped((uint64_t)age_s + missed + 1u);
}

static uint32_t marked_after(uint32_t age_s, uint8_t fresh, uint32_t missed) {
    return fresh != 0u ? clamped((uint64_t)age_s + missed) : signin_pace_age_after(age_s, missed);
}

signin_pace_ages signin_pace_ages_after(const signin_pace *pace, uint32_t missed) {
    signin_pace_ages ages = {.start_age_s = marked_after(pace->start_age_s, pace->start_fresh, missed),
                             .ok_age_s = marked_after(pace->ok_age_s, pace->ok_fresh, missed)};
    return ages;
}

void signin_pace_count(signin_pace *pace, uint32_t missed) {
    pace->start_age_s = marked_after(pace->start_age_s, pace->start_fresh, missed);
    pace->ok_age_s = marked_after(pace->ok_age_s, pace->ok_fresh, missed);
    pace->failure_age_s = marked_after(pace->failure_age_s, pace->failure_fresh, missed);
    pace->start_fresh = 0;
    pace->ok_fresh = 0;
    pace->failure_fresh = 0;
}

bool signin_pace_awaits(const signin_pace *pace, uint32_t call) {
    return pace->in_flight != 0u && call == pace->in_flight;
}

bool signin_pace_host_accepted(core_str_t host) {
    char issuer[SIGNIN_FETCH_HTTPS_PREFIX_BYTES + SIGNIN_HOST_MAX];
    core_str_t taken;
    if (host.ptr == NULL || host.len == 0u || host.len > SIGNIN_HOST_MAX) return false;
    memcpy(issuer, https_prefix, SIGNIN_FETCH_HTTPS_PREFIX_BYTES);
    memcpy(issuer + SIGNIN_FETCH_HTTPS_PREFIX_BYTES, host.ptr, host.len);
    return keyset_issuer_host((core_str_t){issuer, SIGNIN_FETCH_HTTPS_PREFIX_BYTES + host.len}, &taken);
}

uint32_t signin_pace_issuer_shown(const signin_pace *pace) {
    return pace->issuer_bytes <= SIGNIN_HOST_MAX ? pace->issuer_bytes : 0u;
}

bool signin_pace_issuer_known(const signin_pace *pace) {
    return signin_pace_host_accepted((core_str_t){pace->issuer, signin_pace_issuer_shown(pace)});
}

uint32_t signin_pace_next_call(uint32_t last_call) {
    return last_call == UINT32_MAX ? 1u : last_call + 1u;
}

bool signin_pace_readable(uint16_t host_bytes, ev_bytes tail) {
    if (host_bytes > SIGNIN_HOST_MAX) return false;
    return host_bytes == 0u || (tail.bytes != NULL && host_bytes <= tail.len);
}
