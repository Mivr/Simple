#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/src/books_convert_internal.h"

static const char RESERVED[] = "reserved";

convert_rc books_convert_write_line(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    old_bankbook_line_t line;
    books_bankbook_line_set event;
    books_convert_texts texts;
    books_convert_shape shape = {BOOKS_BANKBOOK_LINE_SET, sizeof event, 3, CONVERT_TIME_RULES, 0};
    memcpy(&line, old, sizeof line);
    (void)row;
    if (!books_convert_zero(line.reserved, sizeof line.reserved)) return books_convert_stop(frame, shape.kind, RESERVED, line.reserved[0]);
    books_convert_gather(books, BOOKS_CONVERT_HELD_LINE, old, &texts);
    memset(&event, 0, sizeof event);
    memcpy(&event, old, offsetof(old_bankbook_line_t, reserved));
    event.name_len = (uint8_t)texts.length[0];
    event.reference_len = (uint8_t)texts.length[1];
    event.party_account_len = (uint8_t)texts.length[2];
    event.text_missing = texts.missing;
    return books_convert_finish(books, frame, &event, &shape, &texts);
}

convert_rc books_convert_write_member(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    old_recon_member_t member;
    books_recon_member_added event;
    books_convert_texts texts;
    books_convert_shape shape = {BOOKS_RECON_MEMBER_ADDED, sizeof event, 1, CONVERT_TIME_WHEN, 0};
    memcpy(&member, old, sizeof member);
    (void)row;
    if (!books_convert_zero(member.reserved, sizeof member.reserved)) return books_convert_stop(frame, shape.kind, RESERVED, member.reserved[0]);
    books_convert_gather(books, BOOKS_CONVERT_HELD_MEMBER, old, &texts);
    memset(&event, 0, sizeof event);
    memcpy(&event, old, offsetof(old_recon_member_t, decided_utc));
    event.note_len = (uint8_t)texts.length[0];
    event.text_missing = texts.missing;
    shape.when = member.decided_utc;
    return books_convert_finish(books, frame, &event, &shape, &texts);
}

convert_rc books_convert_write_dissolve(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    old_recon_dissolve_t dissolve;
    books_recon_dissolved event;
    books_convert_texts texts;
    books_convert_shape shape = {BOOKS_RECON_DISSOLVED, sizeof event, 1, CONVERT_TIME_WHEN, 0};
    memcpy(&dissolve, old, sizeof dissolve);
    (void)row;
    if (!books_convert_zero(dissolve.reserved, sizeof dissolve.reserved)) {
        return books_convert_stop(frame, shape.kind, RESERVED, dissolve.reserved[0]);
    }
    books_convert_gather(books, BOOKS_CONVERT_HELD_DISSOLVE, old, &texts);
    memset(&event, 0, sizeof event);
    event.match = dissolve.match;
    event.person = dissolve.person;
    event.reason_len = (uint8_t)texts.length[0];
    event.text_missing = texts.missing;
    shape.when = dissolve.decided_utc;
    return books_convert_finish(books, frame, &event, &shape, &texts);
}
