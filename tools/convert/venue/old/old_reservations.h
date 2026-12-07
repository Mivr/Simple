#ifndef TOOLS_CONVERT_VENUE_OLD_OLD_RESERVATIONS_H
#define TOOLS_CONVERT_VENUE_OLD_OLD_RESERVATIONS_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_RESV_ID_BYTES = 16,
    OLD_RESV_TABLE_BYTES = 16,
    OLD_RESV_REASON_BYTES = 48,
    OLD_RESV_PART_BYTES = 52,
    OLD_RESV_VERSION = 1
};

enum {
    OLD_RESV_PUT = 0x0400,
    OLD_RESV_FAIL = 0x0407,
    OLD_RESV_SET = 0x0440,
    OLD_RESV_CANCELLED_AT = 0x0441,
    OLD_RESV_TEXT_SET = 0x0442,
    OLD_RESV_REMOVED = 0x0443,
    OLD_RESV_CHANGED_OUTSIDE = 0x0444,
    OLD_RESV_REQUESTED = 0x0445,
    OLD_RESV_REQUEST_TEXT_SET = 0x0446,
    OLD_RESV_APPLIED = 0x0447,
    OLD_RESV_FAILED = 0x0448,
    OLD_RESV_CHANGE_FORGOTTEN = 0x0449,
    OLD_RESV_REJECTED = 0x044A
};

typedef struct old_resv_core_t {
    uint8_t identity[OLD_RESV_ID_BYTES];
    uint8_t event[OLD_RESV_ID_BYTES];
    char table[OLD_RESV_TABLE_BYTES];
    int64_t created_utc;
    int64_t updated_utc;
    uint16_t arrival_min;
    uint8_t party;
    uint8_t status;
    char lang[2];
    uint8_t texts;
    uint8_t reserved;
} old_resv_core_t;

typedef struct old_resv_cancelled_t {
    uint8_t identity[OLD_RESV_ID_BYTES];
    int64_t cancelled_utc;
} old_resv_cancelled_t;

typedef struct old_resv_id_t {
    uint8_t identity[OLD_RESV_ID_BYTES];
} old_resv_id_t;

typedef struct old_resv_outside_t {
    uint8_t identity[OLD_RESV_ID_BYTES];
    int64_t updated_utc;
    uint8_t fields;
    uint8_t reserved[7];
} old_resv_outside_t;

typedef struct old_resv_request_t {
    uint8_t resv[OLD_RESV_ID_BYTES];
    uint8_t event[OLD_RESV_ID_BYTES];
    char table[OLD_RESV_TABLE_BYTES];
    int64_t at_utc;
    uint32_t person;
    uint32_t change;
    uint16_t arrival_min;
    uint8_t kind;
    uint8_t fields;
    uint8_t party;
    uint8_t texts;
    char lang[2];
} old_resv_request_t;

typedef struct old_resv_outcome_t {
    uint32_t change;
    uint8_t kind;
    uint8_t fields;
    uint8_t texts;
    uint8_t applies;
    uint8_t resv[OLD_RESV_ID_BYTES];
    char reason[OLD_RESV_REASON_BYTES];
} old_resv_outcome_t;

typedef struct old_resv_change_id_t {
    uint32_t change;
    uint32_t reserved;
} old_resv_change_id_t;

typedef struct old_resv_rejected_t {
    uint8_t identity[OLD_RESV_ID_BYTES];
    uint32_t change;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
} old_resv_rejected_t;

typedef struct old_resv_part_t {
    uint8_t owner[OLD_RESV_ID_BYTES];
    uint8_t field;
    uint8_t part;
    uint8_t parts;
    uint8_t length;
    char text[OLD_RESV_PART_BYTES];
} old_resv_part_t;

_Static_assert(sizeof(old_resv_core_t) == 72, "the old core payload is 72 bytes");
_Static_assert(offsetof(old_resv_core_t, event) == 16, "old_resv_core_t.event is at 16");
_Static_assert(offsetof(old_resv_core_t, table) == 32, "old_resv_core_t.table is at 32");
_Static_assert(offsetof(old_resv_core_t, created_utc) == 48, "old_resv_core_t.created_utc is at 48");
_Static_assert(offsetof(old_resv_core_t, updated_utc) == 56, "old_resv_core_t.updated_utc is at 56");
_Static_assert(offsetof(old_resv_core_t, arrival_min) == 64, "old_resv_core_t.arrival_min is at 64");
_Static_assert(offsetof(old_resv_core_t, party) == 66, "old_resv_core_t.party is at 66");
_Static_assert(offsetof(old_resv_core_t, status) == 67, "old_resv_core_t.status is at 67");
_Static_assert(offsetof(old_resv_core_t, lang) == 68, "old_resv_core_t.lang is at 68");
_Static_assert(offsetof(old_resv_core_t, texts) == 70, "old_resv_core_t.texts is at 70");
_Static_assert(offsetof(old_resv_core_t, reserved) == 71, "old_resv_core_t.reserved is at 71");
_Static_assert(sizeof(old_resv_cancelled_t) == 24, "the old cancelled payload is 24 bytes");
_Static_assert(offsetof(old_resv_cancelled_t, cancelled_utc) == 16, "old_resv_cancelled_t.cancelled_utc is at 16");
_Static_assert(sizeof(old_resv_id_t) == 16, "the old removal payload is 16 bytes");
_Static_assert(sizeof(old_resv_outside_t) == 32, "the old outside payload is 32 bytes");
_Static_assert(offsetof(old_resv_outside_t, updated_utc) == 16, "old_resv_outside_t.updated_utc is at 16");
_Static_assert(offsetof(old_resv_outside_t, fields) == 24, "old_resv_outside_t.fields is at 24");
_Static_assert(sizeof(old_resv_request_t) == 72, "the old request payload is 72 bytes");
_Static_assert(offsetof(old_resv_request_t, at_utc) == 48, "old_resv_request_t.at_utc is at 48");
_Static_assert(offsetof(old_resv_request_t, person) == 56, "old_resv_request_t.person is at 56");
_Static_assert(offsetof(old_resv_request_t, change) == 60, "old_resv_request_t.change is at 60");
_Static_assert(offsetof(old_resv_request_t, arrival_min) == 64, "old_resv_request_t.arrival_min is at 64");
_Static_assert(offsetof(old_resv_request_t, kind) == 66, "old_resv_request_t.kind is at 66");
_Static_assert(offsetof(old_resv_request_t, party) == 68, "old_resv_request_t.party is at 68");
_Static_assert(offsetof(old_resv_request_t, texts) == 69, "old_resv_request_t.texts is at 69");
_Static_assert(offsetof(old_resv_request_t, lang) == 70, "old_resv_request_t.lang is at 70");
_Static_assert(sizeof(old_resv_outcome_t) == 72, "the old outcome payload is 72 bytes");
_Static_assert(offsetof(old_resv_outcome_t, applies) == 7, "old_resv_outcome_t.applies is at 7");
_Static_assert(offsetof(old_resv_outcome_t, resv) == 8, "old_resv_outcome_t.resv is at 8");
_Static_assert(offsetof(old_resv_outcome_t, reason) == 24, "old_resv_outcome_t.reason is at 24");
_Static_assert(sizeof(old_resv_change_id_t) == 8, "the old forgotten payload is 8 bytes");
_Static_assert(sizeof(old_resv_rejected_t) == 24, "the old reservations rejection is 24 bytes");
_Static_assert(offsetof(old_resv_rejected_t, change) == 16, "old_resv_rejected_t.change is at 16");
_Static_assert(offsetof(old_resv_rejected_t, command) == 20, "old_resv_rejected_t.command is at 20");
_Static_assert(offsetof(old_resv_rejected_t, reason) == 22, "old_resv_rejected_t.reason is at 22");
_Static_assert(offsetof(old_resv_rejected_t, field) == 23, "old_resv_rejected_t.field is at 23");
_Static_assert(sizeof(old_resv_part_t) == 72, "the old text part is 72 bytes");
_Static_assert(offsetof(old_resv_part_t, field) == 16, "old_resv_part_t.field is at 16");
_Static_assert(offsetof(old_resv_part_t, length) == 19, "old_resv_part_t.length is at 19");
_Static_assert(offsetof(old_resv_part_t, text) == 20, "old_resv_part_t.text is at 20");

#endif
