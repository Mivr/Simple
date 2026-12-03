#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

enum { OWNER_NUMBER_BYTES = 4, FIELD_TITLE = 0, FIELD_BODY = 1, FIELD_COMMENT = 2 };

static const uint16_t TEXT_AT[VENUE_CONVERT_REQUEST_FIELDS] = {
    0, FEEDBACK_TITLE_MAX, FEEDBACK_TITLE_MAX + FEEDBACK_BODY_MAX,
};

static const uint16_t TEXT_MAX[VENUE_CONVERT_REQUEST_FIELDS] = {
    FEEDBACK_TITLE_MAX, FEEDBACK_BODY_MAX, FEEDBACK_COMMENT_MAX,
};

_Static_assert(sizeof(old_requests_part_t) == sizeof(textparts_part_t), "an old part is a textparts part");

bool venue_convert_owner_number(const uint8_t *owner, uint32_t *number) {
    uint32_t value = 0;
    for (uint32_t index = OWNER_NUMBER_BYTES; index < OLD_REQUESTS_OWNER_BYTES; index++) {
        if (owner[index] != 0) return false;
    }
    for (uint32_t index = 0; index < OWNER_NUMBER_BYTES; index++) value |= (uint32_t)owner[index] << (8u * index);
    *number = value;
    return value != 0;
}

static int part_field(uint16_t type) {
    if (type == OLD_REQUESTS_TITLE_PART) return OLD_REQUESTS_FIELD_TITLE;
    if (type == OLD_REQUESTS_BODY_PART) return OLD_REQUESTS_FIELD_BODY;
    return type == OLD_REQUESTS_COMMENT_PART ? OLD_REQUESTS_FIELD_COMMENT : 0;
}

static uint32_t held_number(const venue_convert_request *request) {
    old_requests_open_t open;
    old_requests_edit_t edit;
    if (request->held == VENUE_CONVERT_REQUEST_EDITED) {
        memcpy(&edit, request->record, sizeof edit);
        return edit.request;
    }
    memcpy(&open, request->record, sizeof open);
    return open.request_id;
}

static bool belongs(const venue_convert_request *request, const convert_old *record) {
    old_requests_part_t part;
    uint32_t number = 0;
    int field = part_field(record->type);
    memcpy(&part, record->payload, sizeof part);
    if (field == 0 || part.field != field) return false;
    if ((request->expects & (1u << (field - 1))) == 0) return false;
    return venue_convert_owner_number(part.owner, &number) && number == held_number(request);
}

bool venue_convert_request_keeps(const venue_convert *venue, const convert_old *record) {
    const venue_convert_request *request = &venue->request;
    if (request->held == VENUE_CONVERT_REQUEST_NONE) return true;
    if (part_field(record->type) != 0) return belongs(request, record);
    return record->type == OLD_REQUESTS_REJECTED && request->queued < VENUE_CONVERT_REQUEST_QUEUE;
}

convert_rc venue_convert_request_queue(venue_convert *venue, const feedback_rejected *event) {
    venue_convert_request *request = &venue->request;
    if (request->queued >= VENUE_CONVERT_REQUEST_QUEUE) return CONVERT_MAPPING;
    request->rejections[request->queued] = *event;
    request->queued++;
    return CONVERT_OK;
}

static bool open_declares(venue_convert_request *request) {
    old_requests_open_t old;
    memcpy(&old, request->record, sizeof old);
    request->declared[FIELD_TITLE] = old.title_len;
    request->declared[FIELD_BODY] = old.body_len;
    request->expects = OLD_REQUESTS_EDITS_TITLE | OLD_REQUESTS_EDITS_BODY;
    return venue_convert_zero(old.reserved, sizeof old.reserved);
}

static bool edit_declares(venue_convert_request *request) {
    old_requests_edit_t old;
    memcpy(&old, request->record, sizeof old);
    request->expects = old.edits & (OLD_REQUESTS_EDITS_TITLE | OLD_REQUESTS_EDITS_BODY);
    if ((request->expects & OLD_REQUESTS_EDITS_TITLE) != 0) request->declared[FIELD_TITLE] = old.title_len;
    if ((request->expects & OLD_REQUESTS_EDITS_BODY) != 0) request->declared[FIELD_BODY] = old.body_len;
    if ((request->expects & OLD_REQUESTS_EDITS_TITLE) == 0 && old.title_len != 0) return false;
    if ((request->expects & OLD_REQUESTS_EDITS_BODY) == 0 && old.body_len != 0) return false;
    return venue_convert_zero(old.reserved, sizeof old.reserved);
}

static bool comment_declares(venue_convert_request *request) {
    old_requests_comment_t old;
    memcpy(&old, request->record, sizeof old);
    request->declared[FIELD_COMMENT] = old.len;
    request->expects = 1u << FIELD_COMMENT;
    return old.reserved == 0;
}

convert_rc venue_convert_request_start(venue_convert *venue, const convert_old *record, venue_convert_request_held held) {
    venue_convert_request *request = &venue->request;
    bool fits;
    memset(request, 0, sizeof *request);
    request->held = held;
    memcpy(request->record, record->payload, sizeof request->record);
    if (held == VENUE_CONVERT_REQUEST_OPENED) fits = open_declares(request);
    else if (held == VENUE_CONVERT_REQUEST_EDITED) fits = edit_declares(request);
    else fits = comment_declares(request);
    if (!fits) memset(request, 0, sizeof *request);
    return fits ? CONVERT_OK : CONVERT_MAPPING;
}

convert_rc venue_convert_request_part(venue_convert *venue, const convert_old *record) {
    venue_convert_request *request = &venue->request;
    old_requests_part_t old;
    textparts_part_t part;
    int index = part_field(record->type) - 1;
    uint16_t room;
    if (request->held == VENUE_CONVERT_REQUEST_NONE || index < 0) return CONVERT_MAPPING;
    memcpy(&old, record->payload, sizeof old);
    memcpy(&part, &old, sizeof part);
    if (!textparts_part_ok(&part)) return CONVERT_MAPPING;
    room = request->declared[index] < TEXT_MAX[index] ? request->declared[index] : TEXT_MAX[index];
    if (textparts_apply(&request->state[index], request->text + TEXT_AT[index], room, &part) == TEXTPARTS_REFUSED) {
        return CONVERT_MAPPING;
    }
    return CONVERT_OK;
}
