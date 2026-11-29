#ifndef RESV_H
#define RESV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "systems/club/base/kit/kit.h"

enum {
    RESV_CAP = 2048,
    RESV_CHANGES_CAP = 256,
    RESV_TEXT_POOL = 229376,
    RESV_TEXT_FIELDS = 5,
    RESV_TABLE_BYTES = 16,
    RESV_REASON_BYTES = 48,
    RESV_NAME_MAX = 128,
    RESV_PHONE_MAX = 32,
    RESV_EMAIL_MAX = 128,
    RESV_NOTES_MAX = 1024,
    RESV_CANCEL_REASON_MAX = 128,
    RESV_BLOB_HEADER = 28,
    RESV_PARTY_MIN = 2,
    RESV_PARTY_MAX = 6,
    RESV_ARRIVAL_LOCAL_MAX = 1439,
    RESV_ARRIVAL_MIRROR_MAX = 1799,
    RESV_TICK_FAILS = 2,
    RESV_MAX_EMIT = 2
};

enum { RESV_SLICE_CORE = CLUB_SLICE_RESERVATIONS, RESV_SLICE_TEXTS = CLUB_SLICE_RESERVATIONS + 1 };

enum {
    RESV_PUT = CLUB_BASE_RESERVATIONS + CLUB_COMMANDS_AT,
    RESV_PUT_CANCELLED,
    RESV_PUT_TEXT,
    RESV_DROP,
    RESV_REQUEST,
    RESV_REQUEST_TEXT,
    RESV_APPLY,
    RESV_FAIL,
    RESV_SET = CLUB_BASE_RESERVATIONS + CLUB_FACTS_AT,
    RESV_CANCELLED_AT,
    RESV_TEXT_SET,
    RESV_REMOVED,
    RESV_CHANGED_OUTSIDE,
    RESV_REQUESTED,
    RESV_REQUEST_TEXT_SET,
    RESV_APPLIED,
    RESV_FAILED,
    RESV_CHANGE_FORGOTTEN,
    RESV_REJECTED
};

enum { RESV_ACTIVE = 1, RESV_CANCELLED = 2, RESV_NOT_BOOKED = 3 };

enum { RESV_UPDATE = 1, RESV_CANCEL = 2, RESV_REINSTATE = 3, RESV_BOOK = 4 };

enum {
    RESV_F_TABLE = 1,
    RESV_F_PARTY = 2,
    RESV_F_ARRIVAL = 4,
    RESV_F_NOTES = 8,
    RESV_F_STATUS = 16,
    RESV_F_EVENT = 32,
    RESV_F_GUEST = 64,
    RESV_F_UPDATABLE = RESV_F_TABLE | RESV_F_PARTY | RESV_F_ARRIVAL | RESV_F_NOTES,
    RESV_F_BOOK = 127
};

enum { RESV_TEXT_NAME = 1, RESV_TEXT_PHONE = 2, RESV_TEXT_EMAIL = 3, RESV_TEXT_NOTES = 4, RESV_TEXT_REASON = 5 };

enum { RESV_T_NAME = 1, RESV_T_PHONE = 2, RESV_T_EMAIL = 4, RESV_T_NOTES = 8, RESV_T_REASON = 16, RESV_T_ALL = 31 };

enum { RESV_CHANGE_FREE = 0, RESV_CHANGE_WAITING = 1, RESV_CHANGE_APPLIED = 2, RESV_CHANGE_FAILED = 3 };

enum { RESV_IN_SYNC = 1, RESV_MARK_WAITING = 2, RESV_MARK_FAILED = 3 };

enum { RESV_REC_USED = 1, RESV_REC_SEEN = 2, RESV_REC_FRESH = 4 };

enum { RESV_OWNER_RECORD = 1, RESV_OWNER_CHANGE = 2 };

enum {
    RESV_REJECT_FULL = 1,
    RESV_REJECT_CHANGES_FULL = 2,
    RESV_REJECT_TEXTS_FULL = 3,
    RESV_REJECT_BAD_FIELD = 4,
    RESV_REJECT_BAD_PARTY = 5,
    RESV_REJECT_BAD_ARRIVAL = 6,
    RESV_REJECT_BAD_TABLE = 7,
    RESV_REJECT_TABLE_TAKEN = 8,
    RESV_REJECT_NO_EVENT = 9,
    RESV_REJECT_EVENT_ENDED = 10,
    RESV_REJECT_UNKNOWN = 11,
    RESV_REJECT_NOT_ACTIVE = 12,
    RESV_REJECT_NOT_CANCELLED = 13,
    RESV_REJECT_BAD_TEXT = 14,
    RESV_REJECT_TEXT_ORDER = 15,
    RESV_REJECT_NOT_WAITING = 16,
    RESV_REJECT_NOT_READY = 17
};

typedef struct {
    uint8_t id[16];
    uint8_t event[16];
    char table[RESV_TABLE_BYTES];
    int64_t created_utc;
    int64_t updated_utc;
    uint16_t arrival_min;
    uint8_t party;
    uint8_t status;
    char lang[2];
    uint8_t texts;
    uint8_t reserved;
} resv_core_t;

typedef struct {
    uint8_t id[16];
    int64_t cancelled_utc;
} resv_cancelled_t;

typedef struct {
    uint8_t id[16];
} resv_id_t;

typedef struct {
    uint8_t id[16];
    int64_t updated_utc;
    uint8_t fields;
    uint8_t reserved[7];
} resv_outside_t;

typedef struct {
    uint8_t resv[16];
    uint8_t event[16];
    char table[RESV_TABLE_BYTES];
    int64_t at_utc;
    uint32_t person;
    uint32_t change;
    uint16_t arrival_min;
    uint8_t kind;
    uint8_t fields;
    uint8_t party;
    uint8_t texts;
    char lang[2];
} resv_request_t;

typedef struct {
    uint32_t change;
    uint8_t kind;
    uint8_t fields;
    uint8_t texts;
    uint8_t applies;
    uint8_t resv[16];
    char reason[RESV_REASON_BYTES];
} resv_outcome_t;

typedef struct {
    uint32_t change;
    uint32_t reserved;
} resv_change_id_t;

typedef struct {
    uint8_t id[16];
    uint32_t change;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
} resv_rejected_t;

_Static_assert(sizeof(resv_core_t) == 72, "RESV_PUT / RESV_SET payload is 72 bytes");
_Static_assert(offsetof(resv_core_t, event) == 16, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, table) == 32, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, created_utc) == 48, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, updated_utc) == 56, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, arrival_min) == 64, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, party) == 66, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, status) == 67, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, lang) == 68, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, texts) == 70, "resv_core_t has no implicit padding");
_Static_assert(offsetof(resv_core_t, reserved) == 71, "resv_core_t has no implicit padding");
_Static_assert(sizeof(resv_cancelled_t) == 24, "RESV_PUT_CANCELLED / RESV_CANCELLED_AT payload is 24 bytes");
_Static_assert(offsetof(resv_cancelled_t, cancelled_utc) == 16, "resv_cancelled_t has no implicit padding");
_Static_assert(sizeof(resv_id_t) == 16, "RESV_DROP / RESV_REMOVED payload is 16 bytes");
_Static_assert(sizeof(resv_outside_t) == 32, "RESV_CHANGED_OUTSIDE payload is 32 bytes");
_Static_assert(offsetof(resv_outside_t, updated_utc) == 16, "resv_outside_t has no implicit padding");
_Static_assert(offsetof(resv_outside_t, fields) == 24, "resv_outside_t has no implicit padding");
_Static_assert(sizeof(resv_request_t) == 72, "RESV_REQUEST / RESV_REQUESTED payload is 72 bytes");
_Static_assert(offsetof(resv_request_t, event) == 16, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, table) == 32, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, at_utc) == 48, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, person) == 56, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, change) == 60, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, arrival_min) == 64, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, kind) == 66, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, fields) == 67, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, party) == 68, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, texts) == 69, "resv_request_t has no implicit padding");
_Static_assert(offsetof(resv_request_t, lang) == 70, "resv_request_t has no implicit padding");
_Static_assert(sizeof(resv_outcome_t) == 72, "RESV_APPLY / RESV_FAIL / RESV_APPLIED / RESV_FAILED payload is 72 bytes");
_Static_assert(offsetof(resv_outcome_t, kind) == 4, "resv_outcome_t has no implicit padding");
_Static_assert(offsetof(resv_outcome_t, applies) == 7, "resv_outcome_t has no implicit padding");
_Static_assert(offsetof(resv_outcome_t, resv) == 8, "resv_outcome_t has no implicit padding");
_Static_assert(offsetof(resv_outcome_t, reason) == 24, "resv_outcome_t has no implicit padding");
_Static_assert(sizeof(resv_change_id_t) == 8, "RESV_CHANGE_FORGOTTEN payload is 8 bytes");
_Static_assert(sizeof(resv_rejected_t) == 24, "RESV_REJECTED payload is 24 bytes");
_Static_assert(offsetof(resv_rejected_t, change) == 16, "resv_rejected_t has no implicit padding");
_Static_assert(offsetof(resv_rejected_t, command) == 20, "resv_rejected_t has no implicit padding");
_Static_assert(offsetof(resv_rejected_t, reason) == 22, "resv_rejected_t has no implicit padding");
_Static_assert(offsetof(resv_rejected_t, field) == 23, "resv_rejected_t has no implicit padding");

typedef struct {
    resv_core_t core;
    int64_t cancelled_utc;
    int64_t outside_utc;
    uint8_t outside_fields;
    uint8_t flags;
    uint8_t reserved[6];
} resv_record_t;

typedef struct {
    resv_request_t request;
    char reason[RESV_REASON_BYTES];
    uint8_t state;
    uint8_t reserved[7];
} resv_change_t;

typedef struct {
    resv_record_t rec[RESV_CAP];
    resv_change_t change[RESV_CHANGES_CAP];
    uint32_t n_records;
    uint32_t last_change;
    uint32_t n_dropped;
    uint32_t n_rejected;
} resv_slice_t;

typedef struct {
    uint8_t owner[16];
    uint8_t kind;
    uint8_t field;
    uint8_t reserved[2];
    textparts_state_t state;
    char text[RESV_NOTES_MAX];
} resv_stage_t;

typedef struct {
    uint32_t used;
    uint32_t n_blobs;
    uint32_t n_refused;
    uint32_t reserved;
    resv_stage_t stage;
    uint8_t pool[RESV_TEXT_POOL];
} resv_texts_t;

_Static_assert(sizeof(resv_record_t) == 96, "a mirror record is 96 bytes");
_Static_assert(offsetof(resv_record_t, cancelled_utc) == 72, "resv_record_t has no implicit padding");
_Static_assert(offsetof(resv_record_t, outside_utc) == 80, "resv_record_t has no implicit padding");
_Static_assert(offsetof(resv_record_t, outside_fields) == 88, "resv_record_t has no implicit padding");
_Static_assert(offsetof(resv_record_t, flags) == 89, "resv_record_t has no implicit padding");
_Static_assert(sizeof(resv_change_t) == 128, "a change entry is 128 bytes");
_Static_assert(offsetof(resv_change_t, reason) == 72, "resv_change_t has no implicit padding");
_Static_assert(offsetof(resv_change_t, state) == 120, "resv_change_t has no implicit padding");
_Static_assert(sizeof(resv_slice_t) == 229392, "the core slice is 229392 bytes");
_Static_assert(sizeof(resv_stage_t) == 1048, "the text stage is 1048 bytes");
_Static_assert(offsetof(resv_stage_t, state) == 20, "resv_stage_t has no implicit padding");
_Static_assert(offsetof(resv_stage_t, text) == 24, "resv_stage_t has no implicit padding");
_Static_assert(sizeof(resv_texts_t) == 230440, "the text slice is 230440 bytes");
_Static_assert(offsetof(resv_texts_t, stage) == 16, "resv_texts_t has no implicit padding");
_Static_assert(offsetof(resv_texts_t, pool) == 1064, "resv_texts_t has no implicit padding");
_Static_assert(sizeof(resv_slice_t) <= 262144, "the core slice keeps the 256 KB guidance");
_Static_assert(sizeof(resv_texts_t) <= 262144, "the text slice keeps the 256 KB guidance");
_Static_assert(RESV_NOTES_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "the longest text fits textparts");

typedef struct {
    resv_core_t core;
    int64_t cancelled_utc;
    int64_t outside_utc;
    uint32_t last_change;
    uint8_t mark;
    uint8_t waiting_fields;
    uint8_t outside_fields;
    uint8_t reserved;
} resv_view_t;

typedef struct {
    resv_request_t request;
    core_str_t text[RESV_TEXT_FIELDS];
} resv_outbound_t;

typedef struct {
    uint32_t records;
    uint32_t waiting;
    uint32_t failed;
    uint32_t bookings_waiting;
} resv_counts_t;

_Static_assert(sizeof(resv_view_t) == 96, "a view is 96 bytes");
_Static_assert(offsetof(resv_view_t, last_change) == 88, "resv_view_t has no implicit padding");
_Static_assert(offsetof(resv_view_t, mark) == 92, "resv_view_t has no implicit padding");
_Static_assert(sizeof(resv_counts_t) == 16, "resv_counts_t has no implicit padding");

extern const ev_type_t resv_types[];
extern const size_t resv_n_types;
extern const club_module_t resv_module;

void resv_fold(void *slice, const ev_t *e);
void resv_texts_fold(void *slice, const ev_t *e);
void resv_react(const void *const *slices, const ev_t *e, rx_emit_t *out);
void resv_tick_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

size_t resv_list_event(const resv_slice_t *s, const uint8_t event[16], bool with_cancelled, resv_view_t *out,
                       size_t cap);
bool resv_view(const resv_slice_t *s, const uint8_t id[16], resv_view_t *out);
core_str_t resv_view_text(const resv_slice_t *s, const resv_texts_t *t, const uint8_t id[16], uint8_t field);
size_t resv_history(const resv_slice_t *s, const uint8_t id[16], const resv_change_t **out, size_t cap);
const resv_change_t *resv_change(const resv_slice_t *s, uint32_t change);
bool resv_next_change(const resv_slice_t *s, const resv_texts_t *t, resv_outbound_t *out);
bool resv_outbound(const resv_slice_t *s, const resv_texts_t *t, uint32_t change, resv_outbound_t *out);
void resv_counts(const resv_slice_t *s, resv_counts_t *out);
size_t resv_record_ids(const resv_slice_t *s, const uint8_t after[16], uint8_t out[][16], size_t cap);
#endif
