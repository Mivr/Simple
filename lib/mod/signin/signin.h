#ifndef LIB_MOD_SIGNIN_SIGNIN_H
#define LIB_MOD_SIGNIN_SIGNIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { SIGNIN_LIMITER_LINES = 10, SIGNIN_LIMITER_WINDOW_S = 60, SIGNIN_LINE_MAX = 1024 };

typedef struct signin_scratch {
    char line[SIGNIN_LINE_MAX];
} signin_scratch;

typedef struct signin_state {
    signin_store keys;
    signin_limiter limiter;
} signin_state;

_Static_assert(sizeof(signin_scratch) == 1024, "the scratch is one line of 1,024 bytes");
_Static_assert(offsetof(signin_state, keys) == 0, "signin_state.keys is at 0");
_Static_assert(offsetof(signin_state, limiter) == SIGNIN_STORE_BYTES, "signin_state.limiter follows the key store");
_Static_assert(sizeof(signin_state) == SIGNIN_STORE_BYTES + SIGNIN_LIMITER_BYTES, "the state is the two parts");

extern const ev_module signin_module;
extern const clockwake_probe signin_clock_probe;

clockwake_need signin_need(const signin_limiter *limiter, uint32_t age_s, bool age_known);
clockwake_need signin_need_view(const ev_view *view, int64_t time_us);

#endif
