#ifndef LIB_MOD_SIGNIN_FETCH_SIGNIN_FETCH_H
#define LIB_MOD_SIGNIN_FETCH_SIGNIN_FETCH_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    SIGNIN_FETCH_SERVICE = 1,
    SIGNIN_FETCH_OPERATION = 1,
    SIGNIN_FETCH_BUDGET_MS = 10000,
    SIGNIN_FETCH_ATTEMPTS = 1,
    SIGNIN_FETCH_ANSWER_MAX = 65536,
    SIGNIN_FETCH_FAILURES_MAX = 255
};

enum {
    SIGNIN_PACE_PERIOD_S = 3600,
    SIGNIN_PACE_TRIGGER_GAP_S = 60,
    SIGNIN_PACE_BACKOFF_FIRST_S = 60,
    SIGNIN_PACE_BACKOFF_MAX_S = 900,
    SIGNIN_PACE_US_PER_S = 1000000
};

enum {
    SIGNIN_FETCH_SCRATCH_BYTES = 8192,
    SIGNIN_FETCH_SESSION_AT = 0,
    SIGNIN_FETCH_ARENA_AT = 2640,
    SIGNIN_FETCH_ARENA_BYTES = 4720,
    SIGNIN_FETCH_ISSUER_AT = 7360,
    SIGNIN_FETCH_ISSUER_BYTES = 264,
    SIGNIN_FETCH_BUILD_AT = 7624,
    SIGNIN_FETCH_BUILD_BYTES = 568
};

typedef struct signin_fetch_after {
    signin_pace pace;
    ev_head head;
    uint8_t begun;
    uint8_t gave_keys;
    uint8_t reserved[6];
} signin_fetch_after;

typedef struct signin_fetch_scratch {
    _Alignas(16) unsigned char parse[SIGNIN_FETCH_SCRATCH_BYTES];
    signin_fetch_after after;
} signin_fetch_scratch;

typedef struct fetch_state {
    signin_pace pace;
} fetch_state;

_Static_assert(offsetof(signin_fetch_scratch, after) == SIGNIN_FETCH_SCRATCH_BYTES, "the copy for the wake follows the parse room");
_Static_assert(sizeof(fetch_state) == SIGNIN_PACE_BYTES, "the state is the pace");
_Static_assert(SIGNIN_FETCH_ARENA_AT == SIGNIN_FETCH_SESSION_AT + sizeof(keyset_session_t), "the arena follows");
_Static_assert(SIGNIN_FETCH_ARENA_AT % 16 == 0, "the arena starts 16-aligned");
_Static_assert(SIGNIN_FETCH_ARENA_BYTES >= sizeof(keyset_store_t) + KEYSET_SCRATCH_BYTES + 16, "parse room");
_Static_assert(SIGNIN_FETCH_ISSUER_AT == SIGNIN_FETCH_ARENA_AT + SIGNIN_FETCH_ARENA_BYTES, "the issuer follows");
_Static_assert(SIGNIN_FETCH_ISSUER_BYTES >= SIGNIN_HOST_MAX + 8, "https:// and the host fit");
_Static_assert(SIGNIN_FETCH_BUILD_AT == SIGNIN_FETCH_ISSUER_AT + SIGNIN_FETCH_ISSUER_BYTES, "the build room follows");
_Static_assert(SIGNIN_FETCH_BUILD_AT + SIGNIN_FETCH_BUILD_BYTES == SIGNIN_FETCH_SCRATCH_BYTES, "the parts fill it");
_Static_assert(SIGNIN_FETCH_BUILD_BYTES > SIGNIN_HOST_MAX, "the host and its end fit the build room");
_Static_assert(SIGNIN_FETCH_ANSWER_MAX == KEYSET_DOC_MAX, "the answer is at most one key document");
_Static_assert(OUTCALL_ARG_BYTES == KEYSET_ARG_BYTES, "the go's argument is the fetch argument");
_Static_assert(OUTCALL_DONE_ARG_BYTES == KEYSET_DONE_ARG_BYTES, "the done argument is the fetch result");

extern const ev_module fetch_module;
extern const clockwake_probe fetch_clock_probe;

clockwake_need fetch_need(const signin_pace *pace);
clockwake_need fetch_need_at(const signin_pace *pace, int64_t time_us);
clockwake_need fetch_need_view(const ev_view *view, int64_t time_us);

#endif
