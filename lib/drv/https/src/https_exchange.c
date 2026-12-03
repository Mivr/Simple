#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

static uint64_t now_ms(const https *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

static bool may_stay_unexchanged(https_outcome outcome) {
    return outcome == HTTPS_UNREACHABLE || outcome == HTTPS_TLS || outcome == HTTPS_TIMEOUT;
}

static https_outcome settle(https_call *call, https_outcome outcome, const https_reply *reply, size_t capacity) {
    call->exchanged = reply->exchanged == 0 && may_stay_unexchanged(outcome) ? 0u : 1u;
    if ((unsigned)outcome > HTTPS_BAD_ANSWER) return HTTPS_BAD_ANSWER;
    if (outcome != HTTPS_ANSWERED) return outcome;
    if (reply->status > OUTCALL_STATUS_MAX) return HTTPS_BAD_ANSWER;
    call->status = reply->status;
    call->retry_after_s = reply->retry_after_s;
    return reply->body_len > capacity ? HTTPS_TOO_LARGE : HTTPS_ANSWERED;
}

void https_exchange_once(https_call *call, const https_filled *filled) {
    https *driver = call->driver;
    const https_request *request = &call->request;
    https_wire wire = {.method = request->method, .host = request->host, .content_type = request->type,
                       .path = filled->outputs[HTTPS_OUT_PATH], .authorization = filled->outputs[HTTPS_OUT_AUTH],
                       .body = filled->outputs[HTTPS_OUT_BODY]};
    size_t capacity = https_capacity(&request->fixed);
    https_exchange exchange = {.wire = &wire, .deadline_ms = now_ms(driver) + https_budget_ms(request->fixed.budget_ms),
                               .answer = driver->answer, .capacity = capacity};
    https_reply reply;
    https_outcome outcome;
    memset(&reply, 0, sizeof reply);
    outcome = driver->config.transport.exchange(driver->config.transport.context, &exchange, &reply);
    https_wipe(driver->work, sizeof driver->work);
    outcome = settle(call, outcome, &reply, capacity);
    if (outcome == HTTPS_ANSWERED) https_answer(call, reply.body_len);
    else (void)https_push_fixed(call, (uint8_t)outcome);
    https_wipe(driver->answer, capacity);
}
