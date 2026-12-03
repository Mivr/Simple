#include <stdbool.h>
#include <stddef.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

bool assign_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

bool assign_bytes_zero(const void *bytes, size_t count) {
    const uint8_t *place = bytes;
    for (size_t index = 0; index < count; index++) {
        if (place[index] != 0) return false;
    }
    return true;
}

bool assign_offset_ok(int16_t offset) {
    return offset >= -STAFF_OFFSET_MAX && offset <= STAFF_OFFSET_MAX;
}

bool assign_pay_ok(int32_t pay_cents) {
    return pay_cents == STAFF_PAY_NONE || (pay_cents >= 0 && pay_cents <= STAFF_PAY_MAX);
}

int64_t assign_clamped_add(int64_t base, int64_t delta) {
    if (delta > 0 && base > INT64_MAX - delta) return INT64_MAX;
    if (delta < 0 && base < INT64_MIN - delta) return INT64_MIN;
    return base + delta;
}
