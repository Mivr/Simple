#include <string.h>

#include "systems/outside/icash/icash_request/src/icash_request_part.h"

icash_arg icash_request_arg_of(const outcall_go *event) {
    icash_arg arg;
    memcpy(&arg, event->arg, sizeof arg);
    return arg;
}

static bool reserved_clear(const icash_arg *arg) {
    for (size_t place = 0; place < sizeof arg->reserved; place++) {
        if (arg->reserved[place] != 0) return false;
    }
    return arg->reserved_tail == 0;
}

bool icash_request_go_valid(const outcall_go *event) {
    icash_arg arg = icash_request_arg_of(event);
    if (event->service != ICASH_REQUEST_SERVICE || event->operation > ICASH_OP_GROUP_UPDATE) return false;
    return arg.now_utc > 0 && reserved_clear(&arg);
}

bool icash_request_is_open(const icash_request_session *part) {
    return part->session == ICASH_REQUEST_SESSION_OPEN;
}

static bool a_step_later(const icash_request_session *part, const outcall_go *event) {
    int64_t now_utc = icash_request_arg_of(event).now_utc;
    return part->login_open == 0 && now_utc >= (int64_t)part->asked_s + ICASH_REQUEST_STEP_S;
}

uint32_t icash_request_asked_s(const uint8_t *arg_bytes) {
    icash_arg arg;
    int64_t now_utc;
    memcpy(&arg, arg_bytes, sizeof arg);
    now_utc = arg.now_utc;
    if (now_utc <= 0) return 0;
    return now_utc >= (int64_t)UINT32_MAX ? UINT32_MAX : (uint32_t)now_utc;
}

icash_request_plan icash_request_plan_of(const icash_request_session *part, const outcall_go *event) {
    if (!icash_request_go_valid(event)) return ICASH_REQUEST_PLAN_REFUSE;
    if (event->operation == ICASH_OP_LOGIN) return ICASH_REQUEST_PLAN_LOGIN;
    if (icash_request_is_open(part)) return ICASH_REQUEST_PLAN_CALL;
    if (part->failed != 0) return a_step_later(part, event) ? ICASH_REQUEST_PLAN_RETRY : ICASH_REQUEST_PLAN_REPORT;
    return ICASH_REQUEST_PLAN_ASK;
}

uint32_t icash_request_next_call(uint32_t call) {
    return call == UINT32_MAX ? 1u : call + 1u;
}

bool icash_request_is_list(uint16_t operation) {
    switch (operation) {
    case ICASH_OP_ITEMS:
    case ICASH_OP_COMPLETED:
    case ICASH_OP_DELETED:
    case ICASH_OP_OPEN:
    case ICASH_OP_GROUPS: return true;
    default: return false;
    }
}

bool icash_request_next_nonce(int64_t last_nonce, int64_t now_utc, int64_t *nonce) {
    if (nonce == NULL || now_utc <= 0) return false;
    if (last_nonce < now_utc) {
        *nonce = now_utc;
        return true;
    }
    if (last_nonce == INT64_MAX) return false;
    *nonce = last_nonce + 1;
    return true;
}

int64_t icash_request_bumped_nonce(int64_t last_nonce) {
    if (last_nonce > INT64_MAX - ICASH_REQUEST_NONCE_BUMP_S) return INT64_MAX;
    return last_nonce + ICASH_REQUEST_NONCE_BUMP_S;
}
