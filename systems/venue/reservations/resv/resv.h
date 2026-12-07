#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_RESV_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_RESV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    RESV_RECORDS_CAP = 2048,
    RESV_ENTRIES_CAP = 256,
    RESV_POOL_BYTES = 229376,
    RESV_TEXT_FIELDS = 5,
    RESV_BLOB_HEADER = 28,
    RESV_TICK_FAILS = 2,
    RESV_NO_SLOT = 0x7FFFFFFF
};

enum { RESV_NOT_BOOKED = 3 };

enum { RESV_ENTRY_FREE = 0, RESV_ENTRY_WAITING = 1, RESV_ENTRY_APPLIED = 2, RESV_ENTRY_FAILED = 3 };

enum { RESV_IN_SYNC = 1, RESV_MARK_WAITING = 2, RESV_MARK_FAILED = 3 };

enum { RESV_RECORD_USED = 1, RESV_RECORD_SEEN = 2, RESV_RECORD_FRESH = 4 };

enum { RESV_OWNER_RECORD = 1, RESV_OWNER_CHANGE = 2 };

typedef struct resv_core {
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
} resv_core;

typedef struct resv_record {
    resv_core core;
    int64_t cancelled_utc;
    int64_t outside_utc;
    uint8_t outside_fields;
    uint8_t flags;
    uint8_t reserved[6];
} resv_record;

typedef struct resv_request {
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
} resv_request;

typedef struct resv_entry {
    resv_request request;
    char reason[RESERVATIONS_OUTCOME_REASON_BYTES];
    uint8_t state;
    uint8_t reserved[7];
} resv_entry;

typedef struct resv_book {
    resv_record records[RESV_RECORDS_CAP];
    resv_entry entries[RESV_ENTRIES_CAP];
    uint32_t n_records;
    uint32_t last_change;
    uint32_t n_dropped;
    uint32_t n_rejected;
    uint32_t used;
    uint32_t n_blobs;
    uint32_t n_refused;
    uint32_t reserved;
    uint8_t pool[RESV_POOL_BYTES];
} resv_book;

typedef struct resv_state {
    resv_book book;
} resv_state;

typedef struct resv_view_row {
    resv_core core;
    int64_t cancelled_utc;
    int64_t outside_utc;
    uint32_t last_change;
    uint8_t mark;
    uint8_t waiting_fields;
    uint8_t outside_fields;
    uint8_t missing;
} resv_view_row;

typedef struct resv_outbound {
    resv_request request;
    core_str_t text[RESV_TEXT_FIELDS];
} resv_outbound;

typedef struct resv_filter {
    uint8_t event[RESERVATIONS_ID_BYTES];
    bool with_cancelled;
} resv_filter;

typedef struct resv_tally {
    uint32_t records;
    uint32_t waiting;
    uint32_t failed;
    uint32_t bookings_waiting;
} resv_tally;

_Static_assert(sizeof(resv_core) == 72, "a record core is 72 bytes");
_Static_assert(sizeof(resv_record) == 96, "a mirror record is 96 bytes");
_Static_assert(offsetof(resv_record, flags) == 89, "resv_record has no implicit padding");
_Static_assert(sizeof(resv_request) == 72, "a change request is 72 bytes");
_Static_assert(offsetof(resv_request, at_utc) == 48, "resv_request has no implicit padding");
_Static_assert(sizeof(resv_entry) == 128, "a change entry is 128 bytes");
_Static_assert(offsetof(resv_entry, state) == 120, "resv_entry has no implicit padding");
_Static_assert(offsetof(resv_book, pool) == 229408, "the pool follows eight counters");
_Static_assert(sizeof(resv_book) == 458784, "the book selector is 458,784 bytes");
_Static_assert(sizeof(resv_view_row) == 96, "a view row is 96 bytes");
_Static_assert(sizeof(resv_tally) == 16, "resv_tally has no implicit padding");

extern const ev_module resv_module;

bool resv_view(const resv_book *book, const uint8_t identity[16], resv_view_row *out);
size_t resv_list_event(const resv_book *book, const resv_filter *filter, resv_view_row *out, size_t cap);
core_str_t resv_view_text(const resv_book *book, const uint8_t identity[16], uint8_t field);
size_t resv_history(const resv_book *book, const uint8_t identity[16], const resv_entry **out, size_t cap);
const resv_entry *resv_entry_of(const resv_book *book, uint32_t change);
bool resv_next_outbound(const resv_book *book, resv_outbound *out);
bool resv_outbound_of(const resv_book *book, uint32_t change, resv_outbound *out);
void resv_counts(const resv_book *book, resv_tally *out);
size_t resv_record_ids(const resv_book *book, const uint8_t after[16], uint8_t out[][16], size_t cap);
bool resv_table_taken(const resv_book *book, const uint8_t self[16], const uint8_t event[16], const char table[16]);
bool resv_booking_room(const resv_book *book);
const resv_entry *resv_forgettable(const resv_book *book);
uint8_t resv_first_misfit(const resv_book *book, uint32_t freed_change, const uint16_t lengths[RESV_TEXT_FIELDS]);

#endif
