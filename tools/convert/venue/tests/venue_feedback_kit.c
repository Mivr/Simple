#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/ds/textparts/textparts.h"
#include "tools/convert/venue/tests/venue_feedback_kit.h"
#include "tools/convert/venue/tests/venue_fuzz_app.h"

void fb_use(void) {
    kit_use(&venue_staff_app, club_host.group_bytes, club_host.window_bytes);
}

void fb_owner(uint8_t *owner, uint32_t number) {
    memset(owner, 0, OLD_REQUESTS_OWNER_BYTES);
    for (uint32_t index = 0; index < 4; index++) owner[index] = (uint8_t)(number >> (8u * index));
}

void fb_open(uint32_t corr, const fb_open_shape *shape) {
    old_requests_open_t old;
    memset(&old, 0, sizeof old);
    old.at_utc = FB_NOW;
    old.request_id = shape->request;
    old.author = FB_AUTHOR;
    old.title_len = shape->title_len;
    old.body_len = shape->body_len;
    old.kind = 1;
    kit_log(OLD_REQUESTS_OPENED, corr, &old, sizeof old);
}

void fb_edit(uint32_t corr, uint8_t edits, const fb_open_shape *shape) {
    old_requests_edit_t old;
    memset(&old, 0, sizeof old);
    old.at_utc = FB_NOW + 10;
    old.request = shape->request;
    old.person = FB_AUTHOR;
    old.title_len = shape->title_len;
    old.body_len = shape->body_len;
    old.edits = edits;
    kit_log(OLD_REQUESTS_EDITED, corr, &old, sizeof old);
}

void fb_comment(uint32_t corr, uint32_t comment, uint32_t request, uint16_t length) {
    old_requests_comment_t old;
    memset(&old, 0, sizeof old);
    old.at_utc = FB_NOW + 20;
    old.comment_id = comment;
    old.request = request;
    old.author = FB_AUTHOR + 1;
    old.len = length;
    kit_log(OLD_REQUESTS_COMMENTED, corr, &old, sizeof old);
}

void fb_status(uint32_t corr, uint32_t request, uint8_t status, const char *note) {
    old_requests_status_t old;
    memset(&old, 0, sizeof old);
    old.at_utc = FB_NOW + 30;
    old.request = request;
    old.person = FB_AUTHOR;
    old.status = status;
    old.from = 1;
    old.note_len = (uint8_t)strlen(note);
    memcpy(old.note, note, old.note_len);
    kit_log(OLD_REQUESTS_STATUS_SET, corr, &old, sizeof old);
}

void fb_rejected(uint32_t corr, uint16_t command, uint8_t reason) {
    old_requests_rejected_t old = {FB_AUTHOR, command, reason, 2};
    kit_log(OLD_REQUESTS_REJECTED, corr, &old, sizeof old);
}

static uint8_t field_of(uint16_t type) {
    if (type == OLD_REQUESTS_TITLE_PART) return OLD_REQUESTS_FIELD_TITLE;
    return type == OLD_REQUESTS_BODY_PART ? OLD_REQUESTS_FIELD_BODY : OLD_REQUESTS_FIELD_COMMENT;
}

typedef struct fb_ref {
    uint16_t type;
    uint32_t corr;
    uint32_t owner;
} fb_ref;

static void put_parts(const fb_ref *ref, const char *text, size_t count) {
    core_str_t whole = {text, strlen(text)};
    size_t parts = textparts_count(whole);
    for (size_t index = 0; index < parts && index < count; index++) {
        textparts_part_t part;
        if (!textparts_make(whole, index, &part)) return;
        fb_owner(part.owner, ref->owner);
        part.field = field_of(ref->type);
        kit_log(ref->type, ref->corr, &part, sizeof part);
    }
}

void fb_text(uint16_t type, uint32_t corr, uint32_t owner, const char *text) {
    fb_ref ref = {type, corr, owner};
    put_parts(&ref, text, TEXTPARTS_MAX_PARTS);
}

void fb_text_cut(uint16_t type, uint32_t corr, uint32_t owner, const char *text) {
    core_str_t whole = {text, strlen(text)};
    fb_ref ref = {type, corr, owner};
    put_parts(&ref, text, textparts_count(whole) - 1u);
}

bool fb_converted(void) {
    convert_report report;
    if (kit_convert(&report) != CONVERT_OK) return false;
    return kit_read() > 0;
}

const requests_book *fb_book(void) {
    return &kit_venue.feedback.book;
}

void fb_long_text(char *text, uint32_t length, char letter) {
    memset(text, letter, length);
    text[length] = 0;
}
