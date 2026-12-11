#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_ICASH_REQUEST_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_ICASH_REQUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/shared/outside_money/outside_money.h"

enum {
    ICASH_REQUEST_SERVICE = 1,
    ICASH_REQUEST_PAGE_ROWS = 100,
    ICASH_REQUEST_LOGIN_BUDGET_MS = 10000,
    ICASH_REQUEST_LOGIN_ATTEMPTS = 1,
    ICASH_REQUEST_NONCE_BUMP_S = 3600,
    ICASH_REQUEST_DELETED_WINDOW_S = 86400,
    ICASH_REQUEST_DEFAULT_HISTORY_S = 604800,
    ICASH_REQUEST_UTC_OFFSET_S = 7200,
    ICASH_REQUEST_LOCAL_TEXT_BYTES = 19,
    ICASH_REQUEST_STATUS_MOST = 8,
    ICASH_REQUEST_MESSAGE_MOST = 256,
    ICASH_REQUEST_SCRATCH_BYTES = 8192,
    ICASH_REQUEST_STEP_S = 60
};

enum { ICASH_REQUEST_SESSION_NONE = 0, ICASH_REQUEST_SESSION_OPEN = 1 };

static const int32_t ICASH_REQUEST_GROUP_ID_MAX = 0x7FFFFFFF;
static const int64_t ICASH_REQUEST_UTC_MAX = 7258032000;

typedef struct icash_request_session {
    int64_t last_nonce;
    uint32_t login_call;
    uint8_t session;
    uint8_t login_open;
    uint8_t failed;
    uint8_t failure_outcome;
    uint16_t failure_status;
    uint8_t reserved[6];
    int64_t asked_utc;
    uint8_t failure_done[ICASH_DONE_BYTES];
} icash_request_session;

typedef struct icash_request_state {
    icash_request_session session;
} icash_request_state;

typedef struct icash_request_scratch {
    _Alignas(16) unsigned char bytes[ICASH_REQUEST_SCRATCH_BYTES];
} icash_request_scratch;

_Static_assert(sizeof(icash_request_session) == 80, "the session part is 80 bytes");
_Static_assert(offsetof(icash_request_session, failure_done) == 32, "icash_request_session has no implicit padding");
_Static_assert(sizeof(icash_request_state) == sizeof(icash_request_session), "the module state is the session");

extern const ev_module icash_request_module;

size_t icash_request_local_text(int64_t utc, char out[ICASH_REQUEST_LOCAL_TEXT_BYTES]);
bool icash_request_next_nonce(int64_t last_nonce, int64_t now_utc, int64_t *nonce);
int64_t icash_request_bumped_nonce(int64_t last_nonce);

#endif
