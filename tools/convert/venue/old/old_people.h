#ifndef TOOLS_CONVERT_VENUE_OLD_OLD_PEOPLE_H
#define TOOLS_CONVERT_VENUE_OLD_OLD_PEOPLE_H

#include <stddef.h>
#include <stdint.h>

enum { OLD_PEOPLE_TEXT_BYTES = 64, OLD_PEOPLE_VERSION = 1 };

enum {
    OLD_PEOPLE_ADD = 0x0200,
    OLD_PEOPLE_RENAME = 0x0201,
    OLD_PEOPLE_SET_EMAIL = 0x0202,
    OLD_PEOPLE_REMOVE = 0x0203,
    OLD_PEOPLE_ADDED = 0x0240,
    OLD_PEOPLE_NAMED = 0x0241,
    OLD_PEOPLE_EMAIL_SET = 0x0242,
    OLD_PEOPLE_REMOVED = 0x0243,
    OLD_PEOPLE_REJECTED = 0x0244
};

typedef struct old_people_text_t {
    uint32_t person;
    uint8_t reserved[4];
    char text[OLD_PEOPLE_TEXT_BYTES];
} old_people_text_t;

typedef struct old_people_ref_t {
    uint32_t person;
    uint32_t reserved;
} old_people_ref_t;

typedef struct old_people_rejected_t {
    uint32_t person;
    uint32_t holder;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} old_people_rejected_t;

_Static_assert(sizeof(old_people_text_t) == 72, "the old text payloads are 72 bytes");
_Static_assert(offsetof(old_people_text_t, text) == 8, "old_people_text_t.text is at 8");
_Static_assert(sizeof(old_people_ref_t) == 8, "the old removal payload is 8 bytes");
_Static_assert(sizeof(old_people_rejected_t) == 12, "the old people rejection is 12 bytes");
_Static_assert(offsetof(old_people_rejected_t, holder) == 4, "old_people_rejected_t.holder is at 4");
_Static_assert(offsetof(old_people_rejected_t, command) == 8, "old_people_rejected_t.command is at 8");
_Static_assert(offsetof(old_people_rejected_t, reason) == 10, "old_people_rejected_t.reason is at 10");

#endif
