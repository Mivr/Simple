#ifndef SHIFTS_H
#define SHIFTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/calendar/cal/cal.h"

enum {
    SHIFTS_POSITIONS_CAP = 32,
    SHIFTS_SERIES_CAP = 64,
    SHIFTS_LINES_CAP = 12,
    SHIFTS_DEFAULT_SHIFTS_CAP = 12,
    SHIFTS_PER_EVENT = 16,
    SHIFTS_EVENTS_CAP = 704,
    SHIFTS_NOTES_CAP = 512,
    SHIFTS_STAGE_LINES = 8,
    SHIFTS_NAME_BYTES = 24,
    SHIFTS_NOTE_BYTES = 52,
    SHIFTS_RANGE_CAP = 64,
    SHIFTS_OFFSET_MAX_MIN = 1440,
    SHIFTS_PAY_MAX_CENTS = 1000000,
    SHIFTS_NO_PAY = -1,
    SHIFTS_FREEZE_LOOKBACK_S = 31 * 86400,
    SHIFTS_FREEZE_PER_TICK = 2,
    SHIFTS_SLICE_BUDGET_BYTES = 262144
};

enum { SHIFTS_SLICE = CLUB_SLICE_STAFF };

enum {
    SHIFTS_PUT_POSITION = CLUB_BASE_STAFF + CLUB_COMMANDS_AT,
    SHIFTS_STAGE_DEFAULTS,
    SHIFTS_COMMIT_DEFAULTS,
    SHIFTS_ASSIGN,
    SHIFTS_UNASSIGN,
    SHIFTS_ADD,
    SHIFTS_REMOVE,
    SHIFTS_PUT_NOTE,
    SHIFTS_POSITION_SET = CLUB_BASE_STAFF + CLUB_FACTS_AT,
    SHIFTS_DEFAULTS_STAGED,
    SHIFTS_DEFAULTS_SET,
    SHIFTS_ROW_SET,
    SHIFTS_ROW_DROPPED,
    SHIFTS_NOTE_SET,
    SHIFTS_EVENT_FROZEN,
    SHIFTS_REJECTED
};

enum { SHIFTS_ROW_ADDED = 1, SHIFTS_ROW_TIMES_FIXED = 2, SHIFTS_ROW_PAY_FIXED = 4, SHIFTS_ROW_REMOVED = 8 };

enum { SHIFTS_FIX_TIMES = 1, SHIFTS_FIX_PAY = 2 };

enum { SHIFTS_FROM_DEFAULTS = 0, SHIFTS_ADDED = 1, SHIFTS_KEPT = 2 };

enum { SHIFTS_STATE_PLANNED = 1, SHIFTS_STATE_STARTED = 2, SHIFTS_STATE_ORPHAN = 3 };

enum { SHIFTS_ENTRY_FREE = 0, SHIFTS_ENTRY_OPEN = 1, SHIFTS_ENTRY_FROZEN = 2 };

enum {
    SHIFTS_REJECT_MALFORMED = 1,
    SHIFTS_REJECT_FULL_POSITIONS = 2,
    SHIFTS_REJECT_FULL_SERIES = 3,
    SHIFTS_REJECT_FULL_EVENTS = 4,
    SHIFTS_REJECT_FULL_EVENT = 5,
    SHIFTS_REJECT_FULL_NOTES = 6,
    SHIFTS_REJECT_NO_EVENT = 7,
    SHIFTS_REJECT_NO_SERIES = 8,
    SHIFTS_REJECT_NO_POSITION = 9,
    SHIFTS_REJECT_NO_SHIFT = 10,
    SHIFTS_REJECT_NO_PERSON = 11,
    SHIFTS_REJECT_TWICE = 12,
    SHIFTS_REJECT_TAKEN = 13,
    SHIFTS_REJECT_BAD_TIME = 14,
    SHIFTS_REJECT_BAD_PAY = 15,
    SHIFTS_REJECT_BAD_TEXT = 16,
    SHIFTS_REJECT_NAME_TAKEN = 17,
    SHIFTS_REJECT_BAD_DEFAULTS = 18
};

typedef struct {
    uint8_t id;
    uint8_t reserved[3];
    int32_t pay_cents;
    char name[SHIFTS_NAME_BYTES];
} shifts_position_t;

typedef struct {
    uint8_t position;
    uint8_t count;
    int16_t start_offset;
    int16_t end_offset;
} shifts_line_t;

typedef struct {
    uint8_t series[CLUB_ID_BYTES];
    uint8_t first;
    uint8_t n;
    uint8_t total;
    uint8_t reserved;
    shifts_line_t line[SHIFTS_STAGE_LINES];
    uint8_t reserved2[4];
} shifts_stage_t;

typedef struct {
    uint8_t series[CLUB_ID_BYTES];
    int64_t since_utc;
    uint8_t total;
    uint8_t reserved[7];
} shifts_commit_t;

typedef struct {
    uint8_t event[CLUB_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t fix;
    uint8_t reserved;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} shifts_put_t;

typedef struct {
    uint8_t event[CLUB_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[2];
} shifts_key_t;

typedef struct {
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} shifts_row_t;

typedef struct {
    uint8_t event[CLUB_ID_BYTES];
    shifts_row_t row;
} shifts_row_set_t;

typedef struct {
    uint8_t event[CLUB_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[2];
    char text[SHIFTS_NOTE_BYTES];
} shifts_note_t;

typedef struct {
    uint8_t event[CLUB_ID_BYTES];
    uint8_t series[CLUB_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
} shifts_frozen_t;

typedef struct {
    uint8_t id[CLUB_ID_BYTES];
    uint16_t command;
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[3];
    uint32_t person;
} shifts_rejected_t;

_Static_assert(sizeof(shifts_position_t) == 32, "SHIFTS_PUT_POSITION / SHIFTS_POSITION_SET payload is 32 bytes");
_Static_assert(offsetof(shifts_position_t, pay_cents) == 4, "shifts_position_t has no implicit padding");
_Static_assert(offsetof(shifts_position_t, name) == 8, "shifts_position_t has no implicit padding");
_Static_assert(sizeof(shifts_line_t) == 6, "a default line is 6 bytes");
_Static_assert(offsetof(shifts_line_t, start_offset) == 2, "shifts_line_t has no implicit padding");
_Static_assert(offsetof(shifts_line_t, end_offset) == 4, "shifts_line_t has no implicit padding");
_Static_assert(sizeof(shifts_stage_t) == 72, "SHIFTS_STAGE_DEFAULTS / SHIFTS_DEFAULTS_STAGED payload is 72 bytes");
_Static_assert(offsetof(shifts_stage_t, first) == 16, "shifts_stage_t has no implicit padding");
_Static_assert(offsetof(shifts_stage_t, line) == 20, "shifts_stage_t has no implicit padding");
_Static_assert(offsetof(shifts_stage_t, reserved2) == 68, "shifts_stage_t has no implicit padding");
_Static_assert(sizeof(shifts_commit_t) == 32, "SHIFTS_COMMIT_DEFAULTS / SHIFTS_DEFAULTS_SET payload is 32 bytes");
_Static_assert(offsetof(shifts_commit_t, since_utc) == 16, "shifts_commit_t has no implicit padding");
_Static_assert(offsetof(shifts_commit_t, total) == 24, "shifts_commit_t has no implicit padding");
_Static_assert(sizeof(shifts_put_t) == 32, "SHIFTS_ASSIGN / SHIFTS_ADD payload is 32 bytes");
_Static_assert(offsetof(shifts_put_t, position) == 16, "shifts_put_t has no implicit padding");
_Static_assert(offsetof(shifts_put_t, person) == 20, "shifts_put_t has no implicit padding");
_Static_assert(offsetof(shifts_put_t, start_offset) == 24, "shifts_put_t has no implicit padding");
_Static_assert(offsetof(shifts_put_t, end_offset) == 26, "shifts_put_t has no implicit padding");
_Static_assert(offsetof(shifts_put_t, pay_cents) == 28, "shifts_put_t has no implicit padding");
_Static_assert(sizeof(shifts_key_t) == 20, "SHIFTS_UNASSIGN / SHIFTS_REMOVE / SHIFTS_ROW_DROPPED payload is 20 bytes");
_Static_assert(offsetof(shifts_key_t, position) == 16, "shifts_key_t has no implicit padding");
_Static_assert(sizeof(shifts_row_t) == 16, "a shift row is 16 bytes");
_Static_assert(offsetof(shifts_row_t, person) == 4, "shifts_row_t has no implicit padding");
_Static_assert(offsetof(shifts_row_t, start_offset) == 8, "shifts_row_t has no implicit padding");
_Static_assert(offsetof(shifts_row_t, pay_cents) == 12, "shifts_row_t has no implicit padding");
_Static_assert(sizeof(shifts_row_set_t) == 32, "SHIFTS_ROW_SET payload is 32 bytes");
_Static_assert(offsetof(shifts_row_set_t, row) == 16, "shifts_row_set_t has no implicit padding");
_Static_assert(sizeof(shifts_note_t) == 72, "SHIFTS_PUT_NOTE / SHIFTS_NOTE_SET payload is 72 bytes");
_Static_assert(offsetof(shifts_note_t, text) == 20, "shifts_note_t has no implicit padding");
_Static_assert(sizeof(shifts_frozen_t) == 48, "SHIFTS_EVENT_FROZEN payload is 48 bytes");
_Static_assert(offsetof(shifts_frozen_t, start_utc) == 32, "shifts_frozen_t has no implicit padding");
_Static_assert(offsetof(shifts_frozen_t, end_utc) == 40, "shifts_frozen_t has no implicit padding");
_Static_assert(sizeof(shifts_rejected_t) == 28, "SHIFTS_REJECTED payload is 28 bytes");
_Static_assert(offsetof(shifts_rejected_t, command) == 16, "shifts_rejected_t has no implicit padding");
_Static_assert(offsetof(shifts_rejected_t, reserved) == 21, "shifts_rejected_t has no implicit padding");
_Static_assert(offsetof(shifts_rejected_t, person) == 24, "shifts_rejected_t has no implicit padding");
_Static_assert(SHIFTS_LINES_CAP <= 16, "the staging mask has one bit per line");
_Static_assert(SHIFTS_STAGE_LINES * 2 >= SHIFTS_LINES_CAP, "two stage commands carry a whole default set");

typedef struct {
    uint8_t series[CLUB_ID_BYTES];
    int64_t since_utc;
    uint8_t n_lines;
    uint8_t n_heads;
    uint8_t reserved[6];
    shifts_line_t line[SHIFTS_LINES_CAP];
} shifts_series_t;

typedef struct {
    uint8_t series[CLUB_ID_BYTES];
    uint8_t total;
    uint8_t reserved;
    uint16_t have;
    uint8_t reserved2[4];
    shifts_line_t line[SHIFTS_LINES_CAP];
} shifts_staging_t;

typedef struct {
    uint8_t id[CLUB_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t state;
    uint8_t n_rows;
    uint8_t reserved[6];
    shifts_row_t row[SHIFTS_PER_EVENT];
} shifts_entry_t;

typedef struct {
    shifts_position_t position[SHIFTS_POSITIONS_CAP];
    shifts_series_t series[SHIFTS_SERIES_CAP];
    shifts_staging_t staging;
    shifts_entry_t event[SHIFTS_EVENTS_CAP];
    shifts_note_t note[SHIFTS_NOTES_CAP];
    uint32_t n_events;
    uint32_t n_series;
    uint32_t n_notes;
    uint32_t n_rejected;
    uint32_t n_unapplied;
    uint32_t reserved;
} shifts_slice_t;

_Static_assert(sizeof(shifts_series_t) == 104, "a series default set is 104 bytes");
_Static_assert(offsetof(shifts_series_t, line) == 32, "shifts_series_t has no implicit padding");
_Static_assert(sizeof(shifts_staging_t) == 96, "the staging area is 96 bytes");
_Static_assert(offsetof(shifts_staging_t, line) == 24, "shifts_staging_t has no implicit padding");
_Static_assert(sizeof(shifts_entry_t) == 296, "an event entry is 296 bytes");
_Static_assert(offsetof(shifts_entry_t, row) == 40, "shifts_entry_t has no implicit padding");
_Static_assert(sizeof(shifts_slice_t) == 253048, "the staff slice is 253048 bytes");
_Static_assert(sizeof(shifts_slice_t) <= SHIFTS_SLICE_BUDGET_BYTES, "the staff slice stays within 256 KiB");

typedef struct {
    uint8_t id[CLUB_ID_BYTES];
    uint8_t series[CLUB_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    const cal_entry_t *cal;
    uint8_t state;
    uint8_t reserved[7];
} shifts_event_t;

typedef struct {
    uint8_t position;
    uint8_t slot;
    uint8_t source;
    uint8_t flags;
    uint32_t person;
    int64_t start_utc;
    int64_t end_utc;
    int32_t pay_cents;
    int16_t start_offset;
    int16_t end_offset;
} shifts_shift_t;

typedef struct {
    shifts_event_t event;
    shifts_shift_t shift;
} shifts_person_shift_t;

extern const ev_type_t shifts_types[];
extern const size_t shifts_n_types;
extern const club_module_t shifts_module;

void shifts_fold(void *slice, const ev_t *e);
void shifts_react(const void *const *slices, const ev_t *e, rx_emit_t *out);
void shifts_freeze_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

const shifts_position_t *shifts_position(const shifts_slice_t *s, uint8_t id);
uint8_t shifts_position_by_name(const shifts_slice_t *s, core_str_t name);
const shifts_series_t *shifts_defaults(const shifts_slice_t *s, const uint8_t series[CLUB_ID_BYTES]);
size_t shifts_default_series(const shifts_slice_t *s, const shifts_series_t **out, size_t cap);

bool shifts_event(const shifts_slice_t *s, const cal_slice_t *cal, const uint8_t id[CLUB_ID_BYTES], shifts_event_t *out);
size_t shifts_events_between(const shifts_slice_t *s, const cal_slice_t *cal, int64_t from_utc, int64_t to_utc,
                             shifts_event_t *out, size_t cap);
size_t shifts_orphans(const shifts_slice_t *s, const cal_slice_t *cal, shifts_event_t *out, size_t cap);
size_t shifts_view(const shifts_slice_t *s, const shifts_event_t *ev, shifts_shift_t *out, size_t cap);
size_t shifts_of_person(const shifts_slice_t *s, const cal_slice_t *cal, uint32_t person, int64_t from_utc,
                        int64_t to_utc, shifts_person_shift_t *out, size_t cap);
core_str_t shifts_note(const shifts_slice_t *s, const uint8_t event[CLUB_ID_BYTES], uint8_t position, uint8_t slot);
bool shifts_store_full(const shifts_slice_t *s);
#endif
