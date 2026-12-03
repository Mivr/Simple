#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

uint32_t venue_convert_length(const char *text, uint32_t capacity) {
    uint32_t length = capacity;
    while (length > 0 && text[length - 1u] == 0) length--;
    return length;
}

bool venue_convert_zero(const unsigned char *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

bool venue_convert_same(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, RESERVATIONS_ID_BYTES) == 0;
}

static void fold_into(const ev_module *module, void *state, const ev_head *head, const unsigned char *payload) {
    for (uint16_t index = 0; index < module->selector_count; index++) {
        const ev_selector *selector = &module->selectors[index];
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind != head->kind) continue;
            selector->folds[fold].fold((unsigned char *)state + selector->offset, head, payload);
        }
    }
}

static void shadow(venue_convert *venue, const ev_head *head) {
    uint16_t scope = (uint16_t)(head->kind / EV_SCOPE_KINDS);
    if (scope == PEOPLE_SCOPE) fold_into(&venue_people_module, &venue->people, head, venue->payload);
    if (scope == RESERVATIONS_SCOPE) fold_into(&resv_module, &venue->reservations, head, venue->payload);
    if (scope == FEEDBACK_SCOPE) fold_into(&requests_module, &venue->feedback, head, venue->payload);
}

convert_rc venue_convert_emit(venue_convert *venue, convert *frame, const venue_convert_out *out) {
    convert_event event = {VENUE_CONVERT_SYSTEM, out->kind, out->bytes, venue->payload, out->time, out->when};
    ev_head written;
    convert_rc result = convert_emit(frame, &event, &written);
    if (result == CONVERT_OK) shadow(venue, &written);
    return result;
}

convert_rc venue_convert_rules(venue_convert *venue, convert *frame, uint16_t kind, uint32_t bytes) {
    venue_convert_out out = {kind, bytes, CONVERT_TIME_RULES, 0};
    return venue_convert_emit(venue, frame, &out);
}
