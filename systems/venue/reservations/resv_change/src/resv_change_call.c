#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

enum { MICROSECONDS = 1000000 };

static const uint16_t text_limits[RESV_TEXT_FIELDS] = {
    RESERVATIONS_NAME_MAX, RESERVATIONS_PHONE_MAX, RESERVATIONS_EMAIL_MAX, RESERVATIONS_NOTES_MAX,
    RESERVATIONS_REASON_MAX,
};

bool resv_change_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

int64_t resv_change_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / MICROSECONDS;
}

bool resv_change_bytes_zero(const void *bytes, uint32_t count) {
    const uint8_t *cursor = bytes;
    for (uint32_t index = 0; index < count; index++) {
        if (cursor[index] != 0u) return false;
    }
    return true;
}

bool resv_change_same_identity(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, RESV_CHANGE_IDENTITY_BYTES) == 0;
}

uint16_t resv_change_text_limit(uint8_t field) {
    if (field < RESERVATIONS_FIELD_NAME || field > RESERVATIONS_FIELD_REASON) return 0;
    return text_limits[field - 1u];
}

uint8_t resv_change_text_mask(const uint16_t *lengths) {
    uint8_t mask = 0;
    for (uint32_t index = 0; index < RESV_TEXT_FIELDS; index++) {
        if (lengths[index] > 0u) mask = (uint8_t)(mask | (1u << index));
    }
    return mask;
}
