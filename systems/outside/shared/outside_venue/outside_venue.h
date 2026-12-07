#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_OUTSIDE_VENUE_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_OUTSIDE_VENUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    OUTSIDE_VENUE_EVENTS_CAP = 512,
    OUTSIDE_VENUE_SERIES_CAP = 64,
    OUTSIDE_VENUE_ID_BYTES = 16,
    OUTSIDE_VENUE_TEXT = 56,
    OUTSIDE_VENUE_UTC_OFFSET_S = 7200,
    OUTSIDE_VENUE_RECORDS_CAP = 2048,
    OUTSIDE_VENUE_ENTRIES_CAP = 256,
    OUTSIDE_VENUE_POOL_BYTES = 229376,
    OUTSIDE_VENUE_TEXT_FIELDS = 5,
    OUTSIDE_VENUE_BLOB_HEADER = 28,
    OUTSIDE_VENUE_STATE_BYTES = 520752
};

enum {
    OUTSIDE_VENUE_ENTRY_FREE = 0,
    OUTSIDE_VENUE_ENTRY_WAITING = 1,
    OUTSIDE_VENUE_ENTRY_APPLIED = 2,
    OUTSIDE_VENUE_ENTRY_FAILED = 3
};

enum { OUTSIDE_VENUE_RECORD_USED = 1, OUTSIDE_VENUE_RECORD_SEEN = 2, OUTSIDE_VENUE_RECORD_FRESH = 4 };

typedef struct outside_venue_event {
    calendar_event_set core;
    char name[OUTSIDE_VENUE_TEXT];
    char slug[OUTSIDE_VENUE_TEXT];
    uint8_t series[OUTSIDE_VENUE_ID_BYTES];
    uint8_t used;
    uint8_t reserved[7];
} outside_venue_event;

typedef struct outside_venue_series {
    uint8_t series_id[OUTSIDE_VENUE_ID_BYTES];
    char name[OUTSIDE_VENUE_TEXT];
} outside_venue_series;

typedef struct outside_venue_calendar {
    outside_venue_event events[OUTSIDE_VENUE_EVENTS_CAP];
    outside_venue_series series[OUTSIDE_VENUE_SERIES_CAP];
    uint32_t n_events;
    uint32_t n_series;
    uint32_t n_rejected;
    uint32_t reserved;
} outside_venue_calendar;

typedef struct outside_venue_core {
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    uint8_t event[RESERVATIONS_ID_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    int64_t created_utc;
    int64_t updated_utc;
    uint16_t arrival_min;
    uint8_t party;
    uint8_t status;
    char lang[RESERVATIONS_LANG_BYTES];
    uint8_t texts;
    uint8_t reserved;
} outside_venue_core;

typedef struct outside_venue_record {
    outside_venue_core core;
    uint8_t flags;
    uint8_t reserved[7];
} outside_venue_record;

typedef struct outside_venue_request {
    uint8_t resv[RESERVATIONS_ID_BYTES];
    uint8_t event[RESERVATIONS_ID_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    int64_t at_utc;
    uint32_t person;
    uint32_t change;
    uint16_t arrival_min;
    uint8_t kind;
    uint8_t fields;
    uint8_t party;
    uint8_t texts;
    char lang[RESERVATIONS_LANG_BYTES];
} outside_venue_request;

typedef struct outside_venue_entry {
    outside_venue_request request;
    char reason[RESERVATIONS_OUTCOME_REASON_BYTES];
    uint8_t state;
    uint8_t reserved[7];
} outside_venue_entry;

typedef struct outside_venue_reservations {
    outside_venue_record records[OUTSIDE_VENUE_RECORDS_CAP];
    outside_venue_entry entries[OUTSIDE_VENUE_ENTRIES_CAP];
    uint32_t n_records;
    uint32_t last_change;
    uint32_t n_dropped;
    uint32_t n_refused;
    uint32_t used;
    uint32_t n_blobs;
    uint32_t reserved[2];
    uint8_t pool[OUTSIDE_VENUE_POOL_BYTES];
} outside_venue_reservations;

typedef struct outside_venue_venue {
    outside_venue_calendar calendar;
    outside_venue_reservations reservations;
} outside_venue_venue;

typedef struct outside_venue_state {
    outside_venue_venue venue;
} outside_venue_state;

typedef struct outside_venue_span {
    int64_t from_utc;
    int64_t to_utc;
} outside_venue_span;

typedef struct outside_venue_outbound {
    outside_venue_request request;
    core_str_t text[OUTSIDE_VENUE_TEXT_FIELDS];
} outside_venue_outbound;

typedef struct outside_venue_tally {
    uint32_t records;
    uint32_t waiting;
    uint32_t failed;
    uint32_t bookings_waiting;
} outside_venue_tally;

_Static_assert(sizeof(outside_venue_event) == 176, "an event entry is 176 bytes");
_Static_assert(offsetof(outside_venue_event, series) == 152, "the series id follows the slug");
_Static_assert(sizeof(outside_venue_series) == 72, "a series record is 72 bytes");
_Static_assert(sizeof(outside_venue_calendar) == 94736, "the calendar part is 94,736 bytes");
_Static_assert(sizeof(outside_venue_core) == 72, "a record core is 72 bytes");
_Static_assert(offsetof(outside_venue_core, arrival_min) == 64, "outside_venue_core has no implicit padding");
_Static_assert(sizeof(outside_venue_record) == 80, "a mirror record is 80 bytes");
_Static_assert(sizeof(outside_venue_request) == 72, "a change request is 72 bytes");
_Static_assert(offsetof(outside_venue_request, at_utc) == 48, "outside_venue_request has no implicit padding");
_Static_assert(sizeof(outside_venue_entry) == 128, "a change entry is 128 bytes");
_Static_assert(offsetof(outside_venue_entry, state) == 120, "outside_venue_entry has no implicit padding");
_Static_assert(offsetof(outside_venue_reservations, pool) == 196640, "the pool follows eight counters");
_Static_assert(sizeof(outside_venue_reservations) == 426016, "the reservations part is 426,016 bytes");
_Static_assert(sizeof(outside_venue_venue) == OUTSIDE_VENUE_STATE_BYTES, "the selector is 520,752 bytes");
_Static_assert(sizeof(outside_venue_state) == OUTSIDE_VENUE_STATE_BYTES, "the module state is the selector");
_Static_assert(sizeof(outside_venue_tally) == 16, "outside_venue_tally has no implicit padding");

extern const ev_module outside_venue_module;

const outside_venue_event *outside_venue_event_of(const outside_venue_venue *state, const uint8_t identity[16]);
const outside_venue_event *outside_venue_event_at(const outside_venue_venue *state, size_t index);
size_t outside_venue_events_between(const outside_venue_venue *state, const outside_venue_span *span,
                                    const outside_venue_event **out, size_t cap);
const outside_venue_series *outside_venue_series_of(const outside_venue_venue *state, const uint8_t series[16]);
const outside_venue_series *outside_venue_series_at(const outside_venue_venue *state, size_t index);
size_t outside_venue_series_list(const outside_venue_venue *state, const outside_venue_series **out, size_t cap);

const outside_venue_record *outside_venue_record_of(const outside_venue_venue *state, const uint8_t identity[16]);
const outside_venue_record *outside_venue_record_at(const outside_venue_venue *state, size_t index);
const outside_venue_entry *outside_venue_entry_of(const outside_venue_venue *state, uint32_t change);
bool outside_venue_next_outbound(const outside_venue_venue *state, outside_venue_outbound *out);
bool outside_venue_outbound_of(const outside_venue_venue *state, uint32_t change, outside_venue_outbound *out);
void outside_venue_counts(const outside_venue_venue *state, outside_venue_tally *out);
size_t outside_venue_record_ids(const outside_venue_venue *state, const uint8_t after[16], uint8_t out[][16], size_t cap);

#endif
