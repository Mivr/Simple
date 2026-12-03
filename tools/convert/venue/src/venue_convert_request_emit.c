#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

enum {
    INDEX_TITLE = 0,
    INDEX_BODY = 1,
    INDEX_COMMENT = 2,
    BODY_AT = FEEDBACK_TITLE_MAX,
    COMMENT_AT = FEEDBACK_TITLE_MAX + FEEDBACK_BODY_MAX
};

static const char BODY_POOL[] = "body_pool_bytes";
static const char COMMENT_POOL[] = "comment_pool_bytes";

convert_rc venue_convert_request_stop(convert *frame, uint16_t kind, const char *field, uint64_t value) {
    frame->report.system = VENUE_CONVERT_SYSTEM;
    frame->report.kind = kind;
    frame->report.field = field;
    frame->report.in_tail = true;
    frame->report.value = value;
    return CONVERT_MAPPING;
}

static bool incomplete(const venue_convert_request *request, uint8_t index) {
    uint16_t declared = request->declared[index];
    const textparts_state_t *state = &request->state[index];
    if (declared == 0) return index != INDEX_BODY;
    return !(textparts_complete(state) && state->len == declared);
}

static uint8_t missing_bits(const venue_convert_request *request) {
    uint8_t bits = 0;
    if ((request->expects & FEEDBACK_EDITS_TITLE) != 0 && incomplete(request, INDEX_TITLE)) bits |= FEEDBACK_MISSING_TITLE;
    if ((request->expects & FEEDBACK_EDITS_BODY) != 0 && incomplete(request, INDEX_BODY)) bits |= FEEDBACK_MISSING_BODY;
    return bits;
}

static uint32_t put_pair(const venue_convert_request *request, unsigned char *tail) {
    uint32_t title = request->state[INDEX_TITLE].len;
    uint32_t body = request->state[INDEX_BODY].len;
    memcpy(tail, request->text, title);
    memcpy(tail + title, request->text + BODY_AT, body);
    return title + body;
}

static uint64_t body_needed(const venue_convert *venue, uint64_t freed, uint64_t added) {
    uint64_t used = venue->feedback.book.body_used;
    return (used - (freed < used ? freed : used)) + added;
}

static convert_rc check_body(convert *frame, uint16_t kind, uint64_t needed) {
    if (needed > REQUESTS_BODY_POOL_BYTES) return venue_convert_request_stop(frame, kind, BODY_POOL, needed);
    return CONVERT_OK;
}

static convert_rc send_pair(venue_convert *venue, convert *frame, const void *event, const venue_convert_out *shape) {
    venue_convert_out out = *shape;
    memcpy(venue->payload, event, out.bytes);
    out.bytes += put_pair(&venue->request, venue->payload + shape->bytes);
    return venue_convert_emit(venue, frame, &out);
}

static feedback_opened opened_event(const venue_convert_request *request, const old_requests_open_t *old) {
    feedback_opened event;
    memset(&event, 0, sizeof event);
    event.request = old->request_id;
    event.author = old->author;
    event.title_bytes = request->state[INDEX_TITLE].len;
    event.body_bytes = request->state[INDEX_BODY].len;
    event.kind = old->kind;
    event.missing = missing_bits(request);
    return event;
}

static convert_rc emit_opened(venue_convert *venue, convert *frame) {
    const requests_book *book = &venue->feedback.book;
    old_requests_open_t old;
    feedback_opened event;
    venue_convert_out out = {FEEDBACK_OPENED, sizeof event, CONVERT_TIME_WHEN, 0};
    convert_rc result = CONVERT_OK;
    memcpy(&old, venue->request.record, sizeof old);
    event = opened_event(&venue->request, &old);
    out.when = old.at_utc;
    if (book->n_requests < FEEDBACK_CAP && old.request_id == book->n_requests + 1u) {
        result = check_body(frame, FEEDBACK_OPENED, body_needed(venue, 0, event.body_bytes));
    }
    return result != CONVERT_OK ? result : send_pair(venue, frame, &event, &out);
}

static feedback_edited edited_event(const venue_convert_request *request, const old_requests_edit_t *old) {
    feedback_edited event;
    memset(&event, 0, sizeof event);
    event.request = old->request;
    event.editor = old->person;
    event.title_bytes = request->state[INDEX_TITLE].len;
    event.body_bytes = request->state[INDEX_BODY].len;
    event.edits = old->edits;
    event.missing = missing_bits(request);
    return event;
}

static convert_rc emit_edited(venue_convert *venue, convert *frame) {
    old_requests_edit_t old;
    feedback_edited event;
    const requests_entry *entry;
    venue_convert_out out = {FEEDBACK_EDITED, sizeof event, CONVERT_TIME_WHEN, 0};
    convert_rc result = CONVERT_OK;
    memcpy(&old, venue->request.record, sizeof old);
    event = edited_event(&venue->request, &old);
    out.when = old.at_utc;
    entry = requests_get(&venue->feedback.book, old.request);
    if (entry != NULL && (old.edits & FEEDBACK_EDITS_BODY) != 0) {
        result = check_body(frame, FEEDBACK_EDITED, body_needed(venue, entry->body_len, event.body_bytes));
    }
    return result != CONVERT_OK ? result : send_pair(venue, frame, &event, &out);
}

static convert_rc check_comment(const venue_convert *venue, convert *frame, const old_requests_comment_t *old, uint32_t bytes) {
    const requests_book *book = &venue->feedback.book;
    uint64_t needed = (uint64_t)book->comment_used + bytes;
    if (requests_get(book, old->request) == NULL || book->n_comments >= FEEDBACK_COMMENTS_CAP) return CONVERT_OK;
    if (old->comment_id != book->n_comments + 1u || needed <= REQUESTS_COMMENT_POOL_BYTES) return CONVERT_OK;
    return venue_convert_request_stop(frame, FEEDBACK_COMMENTED, COMMENT_POOL, needed);
}

static feedback_commented commented_event(const venue_convert_request *request, const old_requests_comment_t *old) {
    feedback_commented event;
    memset(&event, 0, sizeof event);
    event.comment = old->comment_id;
    event.request = old->request;
    event.author = old->author;
    event.text_bytes = request->state[INDEX_COMMENT].len;
    event.missing = incomplete(request, INDEX_COMMENT) ? 1 : 0;
    return event;
}

static convert_rc emit_commented(venue_convert *venue, convert *frame) {
    const venue_convert_request *request = &venue->request;
    old_requests_comment_t old;
    feedback_commented event;
    venue_convert_out out = {FEEDBACK_COMMENTED, sizeof event, CONVERT_TIME_WHEN, 0};
    convert_rc result;
    memcpy(&old, request->record, sizeof old);
    event = commented_event(request, &old);
    out.when = old.at_utc;
    result = check_comment(venue, frame, &old, event.text_bytes);
    if (result != CONVERT_OK) return result;
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, request->text + COMMENT_AT, event.text_bytes);
    out.bytes += event.text_bytes;
    return venue_convert_emit(venue, frame, &out);
}

static convert_rc emit_held(venue_convert *venue, convert *frame) {
    venue_convert_request_held held = venue->request.held;
    if (held == VENUE_CONVERT_REQUEST_OPENED) return emit_opened(venue, frame);
    if (held == VENUE_CONVERT_REQUEST_EDITED) return emit_edited(venue, frame);
    if (held == VENUE_CONVERT_REQUEST_COMMENTED) return emit_commented(venue, frame);
    return CONVERT_OK;
}

convert_rc venue_convert_request_flush(venue_convert *venue, convert *frame) {
    convert_rc result = emit_held(venue, frame);
    for (uint8_t index = 0; index < venue->request.queued && result == CONVERT_OK; index++) {
        memcpy(venue->payload, &venue->request.rejections[index], sizeof venue->request.rejections[index]);
        result = venue_convert_rules(venue, frame, FEEDBACK_REJECTED, sizeof venue->request.rejections[index]);
    }
    memset(&venue->request, 0, sizeof venue->request);
    return result;
}
