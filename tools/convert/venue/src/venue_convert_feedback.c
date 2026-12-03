#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

_Static_assert(OLD_REQUESTS_COMMENT - OLD_REQUESTS_OPEN + FEEDBACK_COMMAND_OPEN == FEEDBACK_COMMAND_COMMENT,
               "the five old commands are the new 1 to 5");

static uint8_t command_of(uint16_t old) {
    if (old < OLD_REQUESTS_OPEN || old > OLD_REQUESTS_COMMENT) return 0;
    return (uint8_t)(old - OLD_REQUESTS_OPEN + FEEDBACK_COMMAND_OPEN);
}

static convert_rc map_rejected(venue_convert *venue, const convert_old *record, convert *frame) {
    old_requests_rejected_t old;
    feedback_rejected event;
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    event.subject = old.subject;
    event.command = command_of(old.command);
    event.reason = old.reason;
    event.field = old.field;
    if (event.command == 0) return CONVERT_MAPPING;
    if (venue->request.held != VENUE_CONVERT_REQUEST_NONE) return venue_convert_request_queue(venue, &event);
    memcpy(venue->payload, &event, sizeof event);
    return venue_convert_rules(venue, frame, FEEDBACK_REJECTED, sizeof event);
}

static bool status_fits(const old_requests_status_t *old) {
    if (old->note_len > OLD_REQUESTS_NOTE_BYTES || old->reserved != 0) return false;
    return venue_convert_zero((const unsigned char *)old->note + old->note_len, OLD_REQUESTS_NOTE_BYTES - old->note_len);
}

static convert_rc map_status(venue_convert *venue, const convert_old *record, convert *frame) {
    old_requests_status_t old;
    feedback_status_set event;
    venue_convert_out out = {FEEDBACK_STATUS_SET, sizeof event, CONVERT_TIME_WHEN, 0};
    memcpy(&old, record->payload, sizeof old);
    if (!status_fits(&old)) return CONVERT_MAPPING;
    memset(&event, 0, sizeof event);
    event.request = old.request;
    event.changer = old.person;
    event.duplicate_of = old.duplicate_of;
    event.note_bytes = old.note_len;
    event.status = old.status;
    event.from_status = old.from;
    out.when = old.at_utc;
    out.bytes += old.note_len;
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, old.note, old.note_len);
    return venue_convert_emit(venue, frame, &out);
}

convert_rc venue_convert_feedback(venue_convert *venue, const convert_old *record, convert *frame) {
    switch (record->type) {
    case OLD_REQUESTS_OPENED: return venue_convert_request_start(venue, record, VENUE_CONVERT_REQUEST_OPENED);
    case OLD_REQUESTS_EDITED: return venue_convert_request_start(venue, record, VENUE_CONVERT_REQUEST_EDITED);
    case OLD_REQUESTS_COMMENTED: return venue_convert_request_start(venue, record, VENUE_CONVERT_REQUEST_COMMENTED);
    case OLD_REQUESTS_TITLE_PART:
    case OLD_REQUESTS_BODY_PART:
    case OLD_REQUESTS_COMMENT_PART: return venue_convert_request_part(venue, record);
    case OLD_REQUESTS_STATUS_SET: return map_status(venue, record, frame);
    case OLD_REQUESTS_REJECTED: return map_rejected(venue, record, frame);
    default: return CONVERT_UNMAPPED;
    }
}
