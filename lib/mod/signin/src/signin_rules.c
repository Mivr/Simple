#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/src/signin_rules.h"

bool signin_logged(const caller_check *check) {
    return check->present == 1u && check->checked == 1u;
}

uint8_t signin_wanted_reason(const caller_check *check) {
    if (check->checked != 1u) return 0;
    if (check->verdict == SIGNIN_VERDICT_NO_KEYS) return SIGNIN_NO_KEYS;
    if (check->verdict == SIGNIN_VERDICT_KID_UNKNOWN) return SIGNIN_UNKNOWN_KEY;
    return 0;
}

bool signin_limiter_take(signin_limiter *limiter, uint32_t *shown) {
    if (limiter->lines == 0u || limiter->window_left_s == 0u) {
        limiter->window_left_s = SIGNIN_LIMITER_WINDOW_S;
        limiter->lines = 0;
        limiter->fresh = 1;
    }
    if (limiter->lines >= SIGNIN_LIMITER_LINES) {
        if (limiter->suppressed < UINT32_MAX) limiter->suppressed++;
        return false;
    }
    limiter->lines++;
    *shown = limiter->suppressed;
    limiter->suppressed = 0;
    return true;
}

void signin_limiter_count(signin_limiter *limiter, uint32_t missed) {
    uint64_t passed = (uint64_t)missed + 1u;
    uint32_t left = limiter->window_left_s < SIGNIN_LIMITER_WINDOW_S ? limiter->window_left_s : SIGNIN_LIMITER_WINDOW_S;
    if (limiter->fresh != 0u) {
        limiter->fresh = 0;
        limiter->window_left_s = left;
        return;
    }
    limiter->window_left_s = passed >= left ? 0u : (uint32_t)(left - passed);
}

core_str_t signin_part(const unsigned char *tail, uint32_t tail_bytes, uint32_t offset, uint32_t bytes) {
    if (tail == NULL || (uint64_t)offset + bytes > tail_bytes) return (core_str_t){"", 0};
    return (core_str_t){(const char *)tail + offset, bytes};
}

bool signin_issuer_readable(const signin_issuer *event, ev_bytes tail) {
    if (event->host_bytes == 0u || event->host_bytes > SIGNIN_HOST_MAX) return false;
    return tail.bytes != NULL && event->host_bytes <= tail.len;
}

bool signin_issuer_held(const signin_store *state, core_str_t issuer) {
    if (state->issuer_bytes == 0u || state->issuer_bytes > SIGNIN_HOST_MAX) return false;
    if (issuer.len != state->issuer_bytes) return false;
    return memcmp(state->issuer, issuer.ptr, issuer.len) == 0;
}

static bool keys_whole(uint32_t keys_bytes) {
    if (keys_bytes > SIGNIN_KEYS_MAX) return false;
    return keys_bytes % KEYSET_KEY_RECORD_BYTES == 0u;
}

bool signin_fetch_taken(const signin_store *state, const signin_keys_fetched *event, ev_bytes tail) {
    if (tail.bytes == NULL || !keys_whole(event->keys_bytes)) return false;
    if ((uint64_t)event->issuer_bytes + event->keys_bytes > tail.len) return false;
    return signin_issuer_held(state, (core_str_t){(const char *)tail.bytes, event->issuer_bytes});
}

static uint64_t first_count(const signin_store *keys, const ev_head *head, uint64_t counted) {
    int64_t now_s = ev_time_known(head) ? signin_whole_seconds(head->time_us) : 0;
    int64_t passed;
    if (keys->age_s != 0u || keys->store.fetched_utc <= 0 || now_s <= 0) return counted;
    passed = now_s - keys->store.fetched_utc;
    if (passed < 1) return 1;
    return (uint64_t)passed < counted ? (uint64_t)passed : counted;
}

uint32_t signin_age_next(const signin_store *keys, const ev_head *head, uint32_t missed) {
    uint64_t aged = (uint64_t)keys->age_s + first_count(keys, head, (uint64_t)missed + 1u);
    return aged >= UINT32_MAX ? UINT32_MAX : (uint32_t)aged;
}

int64_t signin_whole_seconds(int64_t time_us) {
    int64_t seconds = time_us / SIGNIN_US_PER_S;
    if (time_us % SIGNIN_US_PER_S < 0) seconds--;
    return seconds;
}
