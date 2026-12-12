#ifndef SYSTEMS_VENUE_STAFF_SHIFTS_SHIFTS_H
#define SYSTEMS_VENUE_STAFF_SHIFTS_SHIFTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum {
    SHIFTS_POSITIONS_CAP = 32,
    SHIFTS_SERIES_CAP = 64,
    SHIFTS_LINES_CAP = 12,
    SHIFTS_DEFAULT_SHIFTS_CAP = 12,
    SHIFTS_PER_EVENT = 16,
    SHIFTS_EVENTS_CAP = 704,
    SHIFTS_NOTES_CAP = 512,
    SHIFTS_NAME_BYTES = 24,
    SHIFTS_NOTE_BYTES = 52,
    SHIFTS_RANGE_CAP = 64,
    SHIFTS_OFFSET_MAX_MIN = 1440,
    SHIFTS_PAY_MAX_CENTS = 1000000,
    SHIFTS_NO_PAY = -1,
    SHIFTS_FREEZE_LOOKBACK_S = 31 * 86400,
    SHIFTS_FREEZE_PER_TICK = 2,
    SHIFTS_ROSTER_BYTES = 252952,
    SHIFTS_NOT_FOUND = 0xFFFF
};

enum { SHIFTS_FROM_DEFAULTS = 0, SHIFTS_ADDED = 1, SHIFTS_KEPT = 2 };

enum { SHIFTS_STATE_PLANNED = 1, SHIFTS_STATE_STARTED = 2, SHIFTS_STATE_ORPHAN = 3 };

enum { SHIFTS_ENTRY_FREE = 0, SHIFTS_ENTRY_OPEN = 1, SHIFTS_ENTRY_FROZEN = 2 };

typedef struct shifts_position {
    uint8_t number;
    uint8_t reserved[3];
    int32_t pay_cents;
    char name[SHIFTS_NAME_BYTES];
} shifts_position;

typedef struct shifts_line {
    uint8_t position;
    uint8_t count;
    int16_t start_offset;
    int16_t end_offset;
} shifts_line;

typedef struct shifts_series {
    uint8_t series[STAFF_ID_BYTES];
    int64_t since_utc;
    uint8_t n_lines;
    uint8_t n_heads;
    uint8_t reserved[6];
    shifts_line line[SHIFTS_LINES_CAP];
} shifts_series;

typedef struct shifts_row {
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} shifts_row;

typedef struct shifts_entry {
    uint8_t identity[STAFF_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t state;
    uint8_t n_rows;
    uint8_t reserved[6];
    shifts_row row[SHIFTS_PER_EVENT];
} shifts_entry;

typedef struct shifts_note {
    uint8_t event[STAFF_ID_BYTES];
    uint8_t position;
    uint8_t slot;
    uint8_t reserved[2];
    char text[SHIFTS_NOTE_BYTES];
} shifts_note;

typedef struct shifts_roster {
    shifts_position position[SHIFTS_POSITIONS_CAP];
    shifts_series series[SHIFTS_SERIES_CAP];
    shifts_entry event[SHIFTS_EVENTS_CAP];
    shifts_note note[SHIFTS_NOTES_CAP];
    uint32_t n_events;
    uint32_t n_series;
    uint32_t n_notes;
    uint32_t n_rejected;
    uint32_t n_unapplied;
    uint32_t wake_s;
} shifts_roster;

typedef struct shifts_state {
    shifts_roster roster;
} shifts_state;

_Static_assert(sizeof(shifts_position) == 32, "a position is 32 bytes");
_Static_assert(offsetof(shifts_position, pay_cents) == 4, "shifts_position has no implicit padding");
_Static_assert(offsetof(shifts_position, name) == 8, "shifts_position has no implicit padding");
_Static_assert(sizeof(shifts_line) == STAFF_LINE_BYTES, "a default line is 6 bytes");
_Static_assert(sizeof(shifts_series) == 104, "a series default set is 104 bytes");
_Static_assert(offsetof(shifts_series, line) == 32, "shifts_series has no implicit padding");
_Static_assert(sizeof(shifts_row) == 16, "a shift row is 16 bytes");
_Static_assert(offsetof(shifts_row, person) == 4, "shifts_row has no implicit padding");
_Static_assert(offsetof(shifts_row, pay_cents) == 12, "shifts_row has no implicit padding");
_Static_assert(sizeof(shifts_entry) == 296, "an event entry is 296 bytes");
_Static_assert(offsetof(shifts_entry, row) == 40, "shifts_entry has no implicit padding");
_Static_assert(sizeof(shifts_note) == 72, "a note is 72 bytes");
_Static_assert(offsetof(shifts_note, text) == 20, "shifts_note has no implicit padding");
_Static_assert(sizeof(shifts_roster) == SHIFTS_ROSTER_BYTES, "the roster selector is 252,952 bytes");
_Static_assert(sizeof(shifts_state) == sizeof(shifts_roster), "one selector, one state");
_Static_assert(SHIFTS_LINES_CAP == STAFF_LINES_MAX, "the lines of a set are the catalog's");
_Static_assert(SHIFTS_NOTE_BYTES == STAFF_NOTE_MAX, "a note is the catalog's length");

typedef struct shifts_reader {
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
} shifts_reader;

typedef struct shifts_event {
    uint8_t identity[STAFF_ID_BYTES];
    uint8_t series[STAFF_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    const venue_calendar_entry *calendar;
    uint8_t state;
    uint8_t reserved[7];
} shifts_event;

typedef struct shifts_shift {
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
} shifts_shift;

typedef struct shifts_person_shift {
    shifts_event event;
    shifts_shift shift;
} shifts_person_shift;

typedef struct shifts_query {
    uint32_t person;
    int64_t from_utc;
    int64_t to_utc;
} shifts_query;

typedef struct shifts_item {
    uint8_t position;
    uint8_t slot;
    uint8_t source;
    uint8_t flags;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} shifts_item;

typedef struct shifts_scope {
    const shifts_roster *roster;
    const shifts_entry *entry;
    const shifts_series *defaults;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t state;
} shifts_scope;

typedef struct shifts_walk {
    shifts_scope scope;
    uint8_t row;
    uint8_t head;
    uint8_t taken;
} shifts_walk;

typedef struct shifts_place {
    uint8_t position;
    uint8_t slot;
} shifts_place;

extern const ev_module shifts_module;
enum { SHIFTS_BIND_EVENT_SET = 0, SHIFTS_BIND_EVENT_SERIES_SET = 1 };

extern const clockwake_probe shifts_clock_probe;

clockwake_need shifts_need(const shifts_roster *roster, const venue_calendar_calendar *calendar, int64_t time_us);
clockwake_need shifts_need_view(const ev_view *view, int64_t time_us);

const shifts_position *shifts_position_of(const shifts_roster *roster, uint8_t number);
uint8_t shifts_position_by_name(const shifts_roster *roster, core_str_t name);
const shifts_series *shifts_defaults_of(const shifts_roster *roster, const uint8_t series[STAFF_ID_BYTES]);
size_t shifts_default_series(const shifts_roster *roster, const shifts_series **out, size_t cap);

bool shifts_event_of(const shifts_reader *reader, const uint8_t identity[STAFF_ID_BYTES], shifts_event *out);
size_t shifts_events_between(const shifts_reader *reader, const venue_calendar_span *span, shifts_event *out, size_t cap);
size_t shifts_orphans(const shifts_reader *reader, shifts_event *out, size_t cap);
size_t shifts_view(const shifts_roster *roster, const shifts_event *event, shifts_shift *out, size_t cap);
size_t shifts_of_person(const shifts_reader *reader, const shifts_query *query, shifts_person_shift *out, size_t cap);
core_str_t shifts_note_of(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES], uint8_t position, uint8_t slot);
bool shifts_store_full(const shifts_roster *roster);

bool shifts_scope_for(const shifts_reader *reader, const uint8_t identity[STAFF_ID_BYTES], shifts_scope *out);
uint32_t shifts_row_index(const shifts_entry *entry, shifts_place place);
bool shifts_find_shift(const shifts_scope *scope, shifts_place place, shifts_item *out);
size_t shifts_count_shifts(const shifts_scope *scope);
bool shifts_other_holder(const shifts_scope *scope, uint32_t person, shifts_place place, shifts_item *out);
unsigned shifts_top_slot(const shifts_scope *scope, uint8_t position);
bool shifts_takes_work(const shifts_scope *scope);
uint8_t shifts_room_problem(const shifts_scope *scope);
shifts_row shifts_row_for(const shifts_scope *scope, const shifts_item *item);
bool shifts_note_has_room(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES], shifts_place place);
bool shifts_text_ok(core_str_t text);

#endif
