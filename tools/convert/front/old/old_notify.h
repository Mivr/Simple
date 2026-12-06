#ifndef TOOLS_CONVERT_FRONT_OLD_OLD_NOTIFY_H
#define TOOLS_CONVERT_FRONT_OLD_OLD_NOTIFY_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_NOTIFY_TITLE_BYTES = 32,
    OLD_NOTIFY_SUBJECT_BYTES = 16,
    OLD_NOTIFY_NOTE_MAX = 160,
    OLD_NOTIFY_NOTE_POOL = 131072,
    OLD_NOTIFY_NOTE_FIELD = 1,
    OLD_NOTIFY_PART_BYTES = 52,
    OLD_NOTIFY_VERSION = 1
};

enum {
    OLD_NOTIFY_MARK_DONE = 0x0B00,
    OLD_NOTIFY_PUT_NOTE = 0x0B01,
    OLD_NOTIFY_OPENED = 0x0B40,
    OLD_NOTIFY_DONE = 0x0B41,
    OLD_NOTIFY_NOTE_SET = 0x0B42,
    OLD_NOTIFY_REJECTED = 0x0B43,
    OLD_NOTIFY_RAISE = 0x0B80
};

typedef struct old_notify_opened_t {
    int64_t raised_utc;
    int64_t amount_cents;
    uint8_t subject[OLD_NOTIFY_SUBJECT_BYTES];
    char title[OLD_NOTIFY_TITLE_BYTES];
    int32_t night;
    uint16_t kind;
    uint16_t reserved;
} old_notify_opened_t;

typedef struct old_notify_done_t {
    uint32_t notification;
    uint32_t person;
    int64_t done_utc;
    uint16_t note_len;
    uint8_t reserved[6];
} old_notify_done_t;

typedef struct old_notify_rejected_t {
    uint32_t notification;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} old_notify_rejected_t;

typedef struct old_notify_part_t {
    uint8_t owner[OLD_NOTIFY_SUBJECT_BYTES];
    uint8_t field;
    uint8_t part;
    uint8_t n_parts;
    uint8_t len;
    char text[OLD_NOTIFY_PART_BYTES];
} old_notify_part_t;

_Static_assert(sizeof(old_notify_opened_t) == 72, "the old opened payload is 72 bytes");
_Static_assert(offsetof(old_notify_opened_t, amount_cents) == 8, "old_notify_opened_t.amount_cents is at 8");
_Static_assert(offsetof(old_notify_opened_t, subject) == 16, "old_notify_opened_t.subject is at 16");
_Static_assert(offsetof(old_notify_opened_t, title) == 32, "old_notify_opened_t.title is at 32");
_Static_assert(offsetof(old_notify_opened_t, night) == 64, "old_notify_opened_t.night is at 64");
_Static_assert(offsetof(old_notify_opened_t, kind) == 68, "old_notify_opened_t.kind is at 68");
_Static_assert(offsetof(old_notify_opened_t, reserved) == 70, "old_notify_opened_t.reserved is at 70");
_Static_assert(sizeof(old_notify_done_t) == 24, "the old done payload is 24 bytes");
_Static_assert(offsetof(old_notify_done_t, person) == 4, "old_notify_done_t.person is at 4");
_Static_assert(offsetof(old_notify_done_t, done_utc) == 8, "old_notify_done_t.done_utc is at 8");
_Static_assert(offsetof(old_notify_done_t, note_len) == 16, "old_notify_done_t.note_len is at 16");
_Static_assert(offsetof(old_notify_done_t, reserved) == 18, "old_notify_done_t.reserved is at 18");
_Static_assert(sizeof(old_notify_rejected_t) == 8, "the old rejection is 8 bytes");
_Static_assert(offsetof(old_notify_rejected_t, command) == 4, "old_notify_rejected_t.command is at 4");
_Static_assert(offsetof(old_notify_rejected_t, reason) == 6, "old_notify_rejected_t.reason is at 6");
_Static_assert(offsetof(old_notify_rejected_t, reserved) == 7, "old_notify_rejected_t.reserved is at 7");
_Static_assert(sizeof(old_notify_part_t) == 72, "an old note part is 72 bytes");
_Static_assert(offsetof(old_notify_part_t, text) == 20, "old_notify_part_t.text is at 20");

#endif
