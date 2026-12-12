#ifndef LIB_MOD_SIGNIN_CATALOG_SIGNIN_CATALOG_H
#define LIB_MOD_SIGNIN_CATALOG_SIGNIN_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    SIGNIN_ISSUER_BYTES = 8, SIGNIN_KEYS_WANTED_BYTES = 8, SIGNIN_FETCH_NOW_BYTES = 8,
    SIGNIN_FETCH_STATUS_BYTES = 16, SIGNIN_KEYS_FETCHED_BYTES = 8, SIGNIN_HOLD_BYTES = 8
};

enum {
    SIGNIN_HOST_MAX = 253, SIGNIN_KEYS_MAX = 2624, SIGNIN_KEYS_FETCHED_TAIL_MAX = 2877, SIGNIN_KEY_COUNT_MAX = 4,
    SIGNIN_STATUS_MAX = 599, SIGNIN_RETRY_AFTER_MAX = 3600, SIGNIN_OUTCOME_MAX = 10
};

enum { SIGNIN_ISSUER_RESERVED_BYTES = 6, SIGNIN_REASON_RESERVED_BYTES = 7, SIGNIN_HOLD_RESERVED_BYTES = 7 };

enum { SIGNIN_HOLD_SLOTS_MAX = 4 };

enum { SIGNIN_SCHEDULE = 1, SIGNIN_START = 2, SIGNIN_UNKNOWN_KEY = 3, SIGNIN_NO_KEYS = 4, SIGNIN_MANUAL = 5 };

enum { SIGNIN_STARTED = 1, SIGNIN_ENDED = 2 };

enum { SIGNIN_STORE_BYTES = 2904, SIGNIN_STORE_RESERVED_BYTES = 1, SIGNIN_STORE_PAD_BYTES = 3 };

enum { SIGNIN_LIMITER_BYTES = 24, SIGNIN_LIMITER_RESERVED_BYTES = 3 };
enum { SIGNIN_KEYS_MAX_AGE_S = 86400 };

enum { SIGNIN_PACE_BYTES = 328, SIGNIN_PACE_RESERVED_BYTES = 1, SIGNIN_PACE_PAD_BYTES = 3, SIGNIN_PACE_MARK_RESERVED_BYTES = 1,
       SIGNIN_PACE_OK_RESERVED_BYTES = 4 };

typedef struct signin_issuer {
    uint16_t host_bytes;
    uint8_t reserved[SIGNIN_ISSUER_RESERVED_BYTES];
} signin_issuer;

typedef struct signin_keys_wanted {
    uint8_t reason;
    uint8_t reserved[SIGNIN_REASON_RESERVED_BYTES];
} signin_keys_wanted;

typedef struct signin_fetch_now {
    uint8_t reason;
    uint8_t reserved[SIGNIN_REASON_RESERVED_BYTES];
} signin_fetch_now;

typedef struct signin_fetch_status {
    uint32_t call;
    uint8_t phase;
    uint8_t reason;
    uint8_t outcome;
    uint8_t keys;
    uint8_t skipped;
    uint8_t dropped;
    uint16_t http_status;
    uint32_t retry_after_s;
} signin_fetch_status;

typedef struct signin_hold {
    uint8_t slots;
    uint8_t reserved[SIGNIN_HOLD_RESERVED_BYTES];
} signin_hold;

typedef struct signin_keys_fetched {
    uint16_t issuer_bytes;
    uint16_t reserved;
    uint32_t keys_bytes;
} signin_keys_fetched;

typedef struct signin_store {
    uint16_t issuer_bytes;
    uint8_t age_known;
    uint8_t reserved[SIGNIN_STORE_RESERVED_BYTES];
    uint32_t age_s;
    char issuer[SIGNIN_HOST_MAX];
    uint8_t issuer_pad[SIGNIN_STORE_PAD_BYTES];
    keyset_store_t store;
} signin_store;

typedef struct signin_pace {
    uint32_t start_age_s;
    uint32_t ok_age_s;
    uint32_t failure_age_s;
    uint32_t wake_s;
    uint8_t start_fresh;
    uint8_t ok_fresh;
    uint8_t failure_fresh;
    uint8_t mark_reserved[SIGNIN_PACE_MARK_RESERVED_BYTES];
    uint32_t start_s;
    uint32_t last_call;
    uint32_t in_flight;
    uint32_t fetches;
    uint32_t failed_fetches;
    uint32_t retry_after_s;
    uint16_t last_http_status;
    uint16_t issuer_bytes;
    uint8_t last_outcome;
    uint8_t failures;
    uint8_t asked;
    uint8_t reason;
    uint8_t n_keys;
    uint8_t n_skipped;
    uint8_t hold_slots;
    uint8_t reserved[SIGNIN_PACE_RESERVED_BYTES];
    char issuer[SIGNIN_HOST_MAX];
    uint8_t issuer_pad[SIGNIN_PACE_PAD_BYTES];
    uint32_t ok_s;
    uint8_t ok_reserved[SIGNIN_PACE_OK_RESERVED_BYTES];
    uint64_t go_seq;
} signin_pace;

typedef struct signin_limiter {
    uint32_t window_left_s;
    uint32_t lines;
    uint32_t suppressed;
    uint8_t fresh;
    uint8_t reserved[SIGNIN_LIMITER_RESERVED_BYTES];
    uint32_t wake_s;
    uint32_t wake_reserved;
} signin_limiter;

_Static_assert(sizeof(signin_issuer) == SIGNIN_ISSUER_BYTES, "signin_issuer is 8 bytes");
_Static_assert(offsetof(signin_issuer, host_bytes) == 0, "signin_issuer.host_bytes is at 0");
_Static_assert(offsetof(signin_issuer, reserved) == 2, "signin_issuer.reserved is at 2");

_Static_assert(sizeof(signin_keys_wanted) == SIGNIN_KEYS_WANTED_BYTES, "signin_keys_wanted is 8 bytes");
_Static_assert(offsetof(signin_keys_wanted, reason) == 0, "signin_keys_wanted.reason is at 0");
_Static_assert(offsetof(signin_keys_wanted, reserved) == 1, "signin_keys_wanted.reserved is at 1");

_Static_assert(sizeof(signin_fetch_now) == SIGNIN_FETCH_NOW_BYTES, "signin_fetch_now is 8 bytes");
_Static_assert(offsetof(signin_fetch_now, reason) == 0, "signin_fetch_now.reason is at 0");
_Static_assert(offsetof(signin_fetch_now, reserved) == 1, "signin_fetch_now.reserved is at 1");

_Static_assert(sizeof(signin_fetch_status) == SIGNIN_FETCH_STATUS_BYTES, "signin_fetch_status is 16 bytes");
_Static_assert(offsetof(signin_fetch_status, call) == 0, "signin_fetch_status.call is at 0");
_Static_assert(offsetof(signin_fetch_status, phase) == 4, "signin_fetch_status.phase is at 4");
_Static_assert(offsetof(signin_fetch_status, reason) == 5, "signin_fetch_status.reason is at 5");
_Static_assert(offsetof(signin_fetch_status, outcome) == 6, "signin_fetch_status.outcome is at 6");
_Static_assert(offsetof(signin_fetch_status, keys) == 7, "signin_fetch_status.keys is at 7");
_Static_assert(offsetof(signin_fetch_status, skipped) == 8, "signin_fetch_status.skipped is at 8");
_Static_assert(offsetof(signin_fetch_status, dropped) == 9, "signin_fetch_status.dropped is at 9");
_Static_assert(offsetof(signin_fetch_status, http_status) == 10, "signin_fetch_status.http_status is at 10");
_Static_assert(offsetof(signin_fetch_status, retry_after_s) == 12, "signin_fetch_status.retry_after_s is at 12");

_Static_assert(sizeof(signin_hold) == SIGNIN_HOLD_BYTES, "signin_hold is 8 bytes");
_Static_assert(offsetof(signin_hold, slots) == 0, "signin_hold.slots is at 0");
_Static_assert(offsetof(signin_hold, reserved) == 1, "signin_hold.reserved is at 1");

_Static_assert(sizeof(signin_keys_fetched) == SIGNIN_KEYS_FETCHED_BYTES, "signin_keys_fetched is 8 bytes");
_Static_assert(offsetof(signin_keys_fetched, issuer_bytes) == 0, "signin_keys_fetched.issuer_bytes is at 0");
_Static_assert(offsetof(signin_keys_fetched, reserved) == 2, "signin_keys_fetched.reserved is at 2");
_Static_assert(offsetof(signin_keys_fetched, keys_bytes) == 4, "signin_keys_fetched.keys_bytes is at 4");

_Static_assert(sizeof(signin_store) == SIGNIN_STORE_BYTES, "signin_store is 2904 bytes");
_Static_assert(offsetof(signin_store, issuer_bytes) == 0, "signin_store.issuer_bytes is at 0");
_Static_assert(offsetof(signin_store, age_known) == 2, "signin_store.age_known is at 2");
_Static_assert(offsetof(signin_store, reserved) == 3, "signin_store.reserved is at 3");
_Static_assert(offsetof(signin_store, age_s) == 4, "signin_store.age_s is at 4");
_Static_assert(offsetof(signin_store, issuer) == 8, "signin_store.issuer is at 8");
_Static_assert(offsetof(signin_store, issuer_pad) == 261, "signin_store.issuer_pad is at 261");
_Static_assert(offsetof(signin_store, store) == 264, "signin_store.store is at 264");

_Static_assert(sizeof(signin_pace) == SIGNIN_PACE_BYTES, "signin_pace is 328 bytes");
_Static_assert(offsetof(signin_pace, start_age_s) == 0, "signin_pace.start_age_s is at 0");
_Static_assert(offsetof(signin_pace, ok_age_s) == 4, "signin_pace.ok_age_s is at 4");
_Static_assert(offsetof(signin_pace, failure_age_s) == 8, "signin_pace.failure_age_s is at 8");
_Static_assert(offsetof(signin_pace, wake_s) == 12, "signin_pace.wake_s is at 12");
_Static_assert(offsetof(signin_pace, start_fresh) == 16, "signin_pace.start_fresh is at 16");
_Static_assert(offsetof(signin_pace, ok_fresh) == 17, "signin_pace.ok_fresh is at 17");
_Static_assert(offsetof(signin_pace, failure_fresh) == 18, "signin_pace.failure_fresh is at 18");
_Static_assert(offsetof(signin_pace, mark_reserved) == 19, "signin_pace.mark_reserved is at 19");
_Static_assert(offsetof(signin_pace, start_s) == 20, "signin_pace.start_s is at 20");
_Static_assert(offsetof(signin_pace, last_call) == 24, "signin_pace.last_call is at 24");
_Static_assert(offsetof(signin_pace, in_flight) == 28, "signin_pace.in_flight is at 28");
_Static_assert(offsetof(signin_pace, fetches) == 32, "signin_pace.fetches is at 32");
_Static_assert(offsetof(signin_pace, failed_fetches) == 36, "signin_pace.failed_fetches is at 36");
_Static_assert(offsetof(signin_pace, retry_after_s) == 40, "signin_pace.retry_after_s is at 40");
_Static_assert(offsetof(signin_pace, last_http_status) == 44, "signin_pace.last_http_status is at 44");
_Static_assert(offsetof(signin_pace, issuer_bytes) == 46, "signin_pace.issuer_bytes is at 46");
_Static_assert(offsetof(signin_pace, last_outcome) == 48, "signin_pace.last_outcome is at 48");
_Static_assert(offsetof(signin_pace, failures) == 49, "signin_pace.failures is at 49");
_Static_assert(offsetof(signin_pace, asked) == 50, "signin_pace.asked is at 50");
_Static_assert(offsetof(signin_pace, reason) == 51, "signin_pace.reason is at 51");
_Static_assert(offsetof(signin_pace, n_keys) == 52, "signin_pace.n_keys is at 52");
_Static_assert(offsetof(signin_pace, n_skipped) == 53, "signin_pace.n_skipped is at 53");
_Static_assert(offsetof(signin_pace, hold_slots) == 54, "signin_pace.hold_slots is at 54");
_Static_assert(offsetof(signin_pace, reserved) == 55, "signin_pace.reserved is at 55");
_Static_assert(offsetof(signin_pace, issuer) == 56, "signin_pace.issuer is at 56");
_Static_assert(offsetof(signin_pace, issuer_pad) == 309, "signin_pace.issuer_pad is at 309");
_Static_assert(offsetof(signin_pace, ok_s) == 312, "signin_pace.ok_s is at 312");
_Static_assert(offsetof(signin_pace, ok_reserved) == 316, "signin_pace.ok_reserved is at 316");
_Static_assert(offsetof(signin_pace, go_seq) == 320, "signin_pace.go_seq is at 320");

_Static_assert(sizeof(signin_limiter) == SIGNIN_LIMITER_BYTES, "signin_limiter is 24 bytes");
_Static_assert(offsetof(signin_limiter, window_left_s) == 0, "signin_limiter.window_left_s is at 0");
_Static_assert(offsetof(signin_limiter, lines) == 4, "signin_limiter.lines is at 4");
_Static_assert(offsetof(signin_limiter, suppressed) == 8, "signin_limiter.suppressed is at 8");
_Static_assert(offsetof(signin_limiter, fresh) == 12, "signin_limiter.fresh is at 12");
_Static_assert(offsetof(signin_limiter, reserved) == 13, "signin_limiter.reserved is at 13");
_Static_assert(offsetof(signin_limiter, wake_s) == 16, "signin_limiter.wake_s is at 16");
_Static_assert(offsetof(signin_limiter, wake_reserved) == 20, "signin_limiter.wake_reserved is at 20");

_Static_assert(SIGNIN_HOST_MAX == KEYSET_HOST_MAX, "the issuer host maximum is the keyset library's");
_Static_assert(SIGNIN_KEY_COUNT_MAX == KEYSET_KEYS_CAP, "the key count maximum is the keyset library's");
_Static_assert(SIGNIN_KEYS_MAX == KEYSET_KEYS_CAP * KEYSET_KEY_RECORD_BYTES, "the keys are at most four records");
_Static_assert(SIGNIN_KEYS_FETCHED_TAIL_MAX == SIGNIN_HOST_MAX + SIGNIN_KEYS_MAX, "the tail is the host and the keys");

extern const ev_entry signin_issuer_entry;
extern const ev_entry signin_keys_wanted_entry;
extern const ev_entry signin_fetch_now_entry;
extern const ev_entry signin_fetch_status_entry;
extern const ev_entry signin_keys_fetched_entry;
extern const ev_entry signin_hold_entry;
extern const ev_catalog signin_library;

#endif
