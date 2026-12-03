#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

static uint32_t keep_captured(https_call *call, const cred_captured *captured) {
    secrets *store = call->driver->config.secrets;
    secrets_rc taken = SECRETS_OK;
    for (uint8_t index = 0; index < captured->count && index < CRED_RULES && taken == SECRETS_OK; index++) {
        taken = secrets_take(store, captured->names[index], call->request.host, captured->values[index]);
    }
    if (taken == SECRETS_OK) return captured->count;
    https_line_take(call->driver, call->request.host, taken);
    return 0;
}

static uint16_t *plain_bytes_of(outcall_answered *fixed, uint8_t index) {
    if (index == 0) return &fixed->plain_bytes_1;
    if (index == 1) return &fixed->plain_bytes_2;
    return index == 2 ? &fixed->plain_bytes_3 : &fixed->plain_bytes_4;
}

static uint32_t put_plain(outcall_answered *fixed, const cred_captured *captured, unsigned char *tail) {
    uint32_t used = 0;
    fixed->plain_count = captured->plain_count;
    for (uint8_t index = 0; index < captured->plain_count && index < OUTCALL_PLAIN_MAX; index++) {
        core_str_t text = captured->plain_text[index];
        fixed->plain_state[index] = captured->plain_state[index];
        fixed->plain_number[index] = captured->plain_number[index];
        if (text.ptr == NULL || text.len == 0 || text.len > OUTCALL_PLAIN_TEXT_MAX) continue;
        *plain_bytes_of(fixed, index) = (uint16_t)text.len;
        memcpy(tail + used, text.ptr, text.len);
        used += (uint32_t)text.len;
    }
    return used;
}

static void push_captured(https_call *call, const cred_captured *captured, cred_rc verdict) {
    https *driver = call->driver;
    outcall_answered fixed;
    uint32_t tail;
    if (verdict != CRED_OK) https_line_capture(driver, call->request.host, verdict);
    https_answered(call, HTTPS_ANSWERED, &fixed);
    fixed.captured = verdict == CRED_OK ? keep_captured(call, captured) : 0u;
    tail = put_plain(&fixed, captured, driver->work + sizeof fixed);
    memcpy(driver->work, &fixed, sizeof fixed);
    (void)https_push(driver, call->row, driver->work, (uint32_t)sizeof fixed + tail);
    https_wipe(driver->work, sizeof fixed + tail);
}

void https_answer_captured(https_call *call, size_t body_len) {
    cred_captured captured;
    core_str_t body = {.ptr = (const char *)call->driver->answer, .len = body_len};
    cred_rc verdict = cred_capture(call->request.capture, body, &captured);
    if (https_plain_finds(call->driver, &captured)) https_refuse(call, body_len);
    else push_captured(call, &captured, verdict);
    https_wipe(&captured, sizeof captured);
}
