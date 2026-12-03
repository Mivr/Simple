#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

_Static_assert(STAFF_SHIFT_COMMAND_LAST == 7, "the seven new shift commands");
_Static_assert(OLD_STAFF_NOTE_BYTES == STAFF_NOTE_MAX, "a note keeps its limit");
_Static_assert(sizeof(old_shifts_note_t) == offsetof(old_shifts_note_t, text) + OLD_STAFF_NOTE_BYTES, "an old note ends in its text");
_Static_assert(offsetof(old_shifts_rejected_t, person) + sizeof(uint32_t) == offsetof(staff_shift_refusal, reserved_tail),
               "a refusal keeps its leading 28 bytes");

static uint16_t command_of(uint16_t old) {
    if (old < OLD_SHIFTS_PUT_POSITION || old > OLD_SHIFTS_PUT_NOTE) return 0;
    if (old <= OLD_SHIFTS_PUT_POSITION + 1) return (uint16_t)(old - OLD_SHIFTS_PUT_POSITION + 1);
    return (uint16_t)(old - OLD_SHIFTS_PUT_POSITION);
}

static convert_rc map_row_dropped(venue_convert *venue, const convert_old *record, convert *frame) {
    old_shifts_key_t old;
    staff_row_drop event;
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    memcpy(event.event, old.event, sizeof event.event);
    event.position = old.position;
    event.slot = old.slot;
    memcpy(event.reserved, old.reserved, sizeof old.reserved);
    memcpy(venue->payload, &event, sizeof event);
    return venue_convert_rules(venue, frame, STAFF_SHIFTS_ROW_DROPPED, sizeof event);
}

static convert_rc map_note(venue_convert *venue, const convert_old *record, convert *frame) {
    old_shifts_note_t old;
    staff_note event;
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    memcpy(event.event, old.event, sizeof event.event);
    event.position = old.position;
    event.slot = old.slot;
    event.note_bytes = (uint16_t)venue_convert_length(old.text, OLD_STAFF_NOTE_BYTES);
    memcpy(&event.reserved, old.reserved, sizeof old.reserved);
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, old.text, event.note_bytes);
    return venue_convert_rules(venue, frame, STAFF_SHIFTS_NOTE_SET, (uint32_t)sizeof event + event.note_bytes);
}

static convert_rc map_rejected(venue_convert *venue, const convert_old *record, convert *frame) {
    old_shifts_rejected_t old;
    staff_shift_refusal event;
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    memcpy(&event, &old, sizeof old);
    event.command = command_of(old.command);
    if (event.command == 0) return CONVERT_MAPPING;
    memcpy(venue->payload, &event, sizeof event);
    return venue_convert_rules(venue, frame, STAFF_SHIFTS_REJECTED, sizeof event);
}

static convert_rc shifts(venue_convert *venue, const convert_old *record, convert *frame) {
    switch (record->type) {
    case OLD_SHIFTS_DEFAULTS_STAGED: return venue_convert_stage_defaults(venue, record);
    case OLD_SHIFTS_DEFAULTS_SET: return venue_convert_commit_defaults(venue, record, frame);
    case OLD_SHIFTS_ROW_DROPPED: return map_row_dropped(venue, record, frame);
    case OLD_SHIFTS_NOTE_SET: return map_note(venue, record, frame);
    case OLD_SHIFTS_REJECTED: return map_rejected(venue, record, frame);
    default: return CONVERT_UNMAPPED;
    }
}

convert_rc venue_convert_staff(venue_convert *venue, const convert_old *record, convert *frame) {
    if (record->type >= OLD_CONTRACTS_CONTRACT_SET) return venue_convert_contracts(venue, record, frame);
    return shifts(venue, record, frame);
}
