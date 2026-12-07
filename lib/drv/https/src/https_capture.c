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

typedef struct https_kept {
    uint64_t plain_number[OUTCALL_PLAIN_MAX];
    uint32_t captured;
    uint32_t tail;
    uint16_t plain_bytes[OUTCALL_PLAIN_MAX];
    uint8_t plain_state[OUTCALL_PLAIN_MAX];
    uint8_t plain_count;
} https_kept;

static uint32_t put_plain(https_kept *kept, const cred_captured *captured, unsigned char *tail) {
    uint32_t used = 0;
    kept->plain_count = captured->plain_count;
    for (uint8_t index = 0; index < captured->plain_count && index < OUTCALL_PLAIN_MAX; index++) {
        core_str_t text = captured->plain_text[index];
        kept->plain_state[index] = captured->plain_state[index];
        kept->plain_number[index] = captured->plain_number[index];
        if (text.ptr == NULL || text.len == 0 || text.len > OUTCALL_PLAIN_TEXT_MAX) continue;
        kept->plain_bytes[index] = (uint16_t)text.len;
        memcpy(tail + used, text.ptr, text.len);
        used += (uint32_t)text.len;
    }
    return used;
}

static void keep_plain(https_call *call, const cred_captured *captured, cred_rc verdict, https_kept *kept) {
    https *driver = call->driver;
    memset(kept, 0, sizeof *kept);
    if (verdict != CRED_OK) https_line_capture(driver, call->request.host, verdict);
    kept->captured = verdict == CRED_OK ? keep_captured(call, captured) : 0u;
    kept->tail = put_plain(kept, captured, driver->work + sizeof(outcall_answered));
}

static bool kept_from_body(https_call *call, size_t body_len, https_kept *kept) {
    cred_captured captured;
    core_str_t body = {.ptr = (const char *)call->driver->answer, .len = body_len};
    cred_rc verdict = cred_capture(call->request.capture, body, &captured);
    bool refused = https_plain_finds(call->driver, &captured);
    if (!refused) keep_plain(call, &captured, verdict, kept);
    https_wipe(&captured, sizeof captured);
    return !refused;
}

static void push_kept(https_call *call, const https_kept *kept) {
    https *driver = call->driver;
    outcall_answered fixed;
    https_answered(call, HTTPS_ANSWERED, &fixed);
    fixed.captured = kept->captured;
    fixed.plain_count = kept->plain_count;
    memcpy(fixed.plain_state, kept->plain_state, sizeof fixed.plain_state);
    memcpy(fixed.plain_number, kept->plain_number, sizeof fixed.plain_number);
    fixed.plain_bytes_1 = kept->plain_bytes[0];
    fixed.plain_bytes_2 = kept->plain_bytes[1];
    fixed.plain_bytes_3 = kept->plain_bytes[2];
    fixed.plain_bytes_4 = kept->plain_bytes[3];
    memcpy(driver->work, &fixed, sizeof fixed);
    (void)https_push(driver, call->row, driver->work, (uint32_t)sizeof fixed + kept->tail);
    https_wipe(driver->work, sizeof fixed + kept->tail);
}

void https_answer_captured(https_call *call, size_t body_len) {
    https_kept kept;
    if (kept_from_body(call, body_len, &kept)) push_kept(call, &kept);
    else https_refuse(call, body_len);
}
