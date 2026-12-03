#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

enum { BLOB_KIND_AT = 16, BLOB_LENGTHS_AT = 18, CHANGE_NUMBER_BYTES = 4, OLD_COMMANDS = 8 };

_Static_assert(sizeof(old_resv_outside_t) == sizeof(reservations_outside), "an outside change keeps its layout");
_Static_assert(sizeof(old_resv_rejected_t) == sizeof(reservations_rejected), "a rejection keeps its layout");
_Static_assert(offsetof(reservations_rejected, command) == offsetof(old_resv_rejected_t, command), "command at 20");
_Static_assert(RESERVATIONS_COMMAND_FAIL == OLD_COMMANDS, "the eight old commands are the new 1 to 8");

static const uint16_t TEXT_MAX[VENUE_CONVERT_TEXT_FIELDS] = {
    RESERVATIONS_NAME_MAX, RESERVATIONS_PHONE_MAX, RESERVATIONS_EMAIL_MAX, RESERVATIONS_NOTES_MAX,
    RESERVATIONS_REASON_MAX,
};

uint8_t venue_convert_text_bit(uint8_t field) {
    if (field < RESERVATIONS_FIELD_NAME || field > RESERVATIONS_FIELD_REASON) return 0;
    return (uint8_t)(1u << (field - 1u));
}

uint16_t venue_convert_text_max(uint8_t field) {
    if (venue_convert_text_bit(field) == 0) return 0;
    return TEXT_MAX[field - 1u];
}

void venue_convert_change_owner(uint8_t *owner, uint32_t change) {
    memset(owner, 0, RESERVATIONS_ID_BYTES);
    for (uint32_t index = 0; index < CHANGE_NUMBER_BYTES; index++) owner[index] = (uint8_t)(change >> (8u * index));
}

static uint32_t blob_length(const resv_book *book, uint32_t offset, uint8_t field) {
    const uint8_t *place = book->pool + offset + BLOB_LENGTHS_AT + 2u * (field - 1u);
    return (uint32_t)place[0] | ((uint32_t)place[1] << 8);
}

static uint32_t blob_before(const resv_book *book, uint32_t offset, uint8_t field) {
    uint32_t sum = 0;
    for (uint8_t before = RESERVATIONS_FIELD_NAME; before < field; before++) sum += blob_length(book, offset, before);
    return sum;
}

core_str_t venue_convert_pool_text(const resv_book *book, const uint8_t *owner, uint8_t field) {
    core_str_t none = {NULL, 0};
    uint32_t offset = 0;
    if (book->used > RESV_POOL_BYTES || venue_convert_text_bit(field) == 0) return none;
    while (offset + RESV_BLOB_HEADER <= book->used) {
        uint32_t size = RESV_BLOB_HEADER + blob_before(book, offset, RESERVATIONS_FIELD_REASON + 1);
        bool record = book->pool[offset + BLOB_KIND_AT] == RESV_OWNER_RECORD;
        if (size > book->used - offset) break;
        if (record && venue_convert_same(book->pool + offset, owner)) {
            uint32_t start = offset + RESV_BLOB_HEADER + blob_before(book, offset, field);
            return (core_str_t){(const char *)book->pool + start, blob_length(book, offset, field)};
        }
        offset += size;
    }
    return none;
}

static uint16_t command_of(uint16_t old) {
    if (old < OLD_RESV_PUT || old > OLD_RESV_FAIL) return 0;
    return (uint16_t)(old - OLD_RESV_PUT + RESERVATIONS_COMMAND_PUT);
}

static convert_rc companion_or_emit(venue_convert *venue, convert *frame, uint16_t kind, uint16_t bytes) {
    if (venue->hold.held == VENUE_CONVERT_HELD_SET || venue->hold.held == VENUE_CONVERT_HELD_REQUESTED) {
        venue_convert_hold_companion(venue, kind, venue->payload, bytes);
        return CONVERT_OK;
    }
    return venue_convert_rules(venue, frame, kind, bytes);
}

static convert_rc map_rejected(venue_convert *venue, const convert_old *record, convert *frame) {
    reservations_rejected event;
    memcpy(&event, record->payload, sizeof event);
    event.command = command_of(event.command);
    if (event.command == 0) return CONVERT_MAPPING;
    memcpy(venue->payload, &event, sizeof event);
    return companion_or_emit(venue, frame, RESERVATIONS_REJECTED, sizeof event);
}

static convert_rc map_outside(venue_convert *venue, const convert_old *record, convert *frame) {
    memcpy(venue->payload, record->payload, sizeof(reservations_outside));
    return companion_or_emit(venue, frame, RESERVATIONS_CHANGED_OUTSIDE, sizeof(reservations_outside));
}

static convert_rc hold(venue_convert *venue, const convert_old *record, venue_convert_held held) {
    venue_convert_hold_core(venue, record, held);
    return CONVERT_OK;
}

convert_rc venue_convert_reservations(venue_convert *venue, const convert_old *record, convert *frame) {
    switch (record->type) {
    case OLD_RESV_SET: return hold(venue, record, VENUE_CONVERT_HELD_SET);
    case OLD_RESV_REQUESTED: return hold(venue, record, VENUE_CONVERT_HELD_REQUESTED);
    case OLD_RESV_TEXT_SET: return venue_convert_part(venue, record, RESV_OWNER_RECORD, frame);
    case OLD_RESV_REQUEST_TEXT_SET: return venue_convert_part(venue, record, RESV_OWNER_CHANGE, frame);
    case OLD_RESV_CHANGED_OUTSIDE: return map_outside(venue, record, frame);
    case OLD_RESV_REJECTED: return map_rejected(venue, record, frame);
    default: return CONVERT_UNMAPPED;
    }
}
