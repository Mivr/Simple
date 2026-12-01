#ifndef ALERTS_H
#define ALERTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    NOTIFY_CAP = 2048,
    NOTIFY_INDEX_SLOTS = 4096,
    NOTIFY_TITLE_BYTES = 32,
    NOTIFY_NOTE_MAX = 160,
    NOTIFY_NOTE_POOL = 131072,
    NOTIFY_FIELD_NOTE = 1,
    NOTIFY_MAX_EMIT = 1,
    NOTIFY_TYPE_VERSION = 1,
    NOTIFY_RANK = CLUB_RANK_ROOT + 1,
    NOTIFY_SLICE = CLUB_SLICE_NOTIFY,
    NOTIFY_NOTES_SLICE = CLUB_SLICE_NOTIFY + 1
};

enum {
    NOTIFY_MARK_DONE = CLUB_BASE_NOTIFY + CLUB_COMMANDS_AT,
    NOTIFY_PUT_NOTE,
    NOTIFY_OPENED = CLUB_BASE_NOTIFY + CLUB_FACTS_AT,
    NOTIFY_DONE,
    NOTIFY_NOTE_SET,
    NOTIFY_REJECTED,
    NOTIFY_RAISE = CLUB_BASE_NOTIFY + CLUB_SIGNALS_AT
};

typedef enum {
    NOTIFY_KIND_PAYMENT_OVERDUE = CLUB_BASE_BANK + 0x01,
    NOTIFY_KIND_CARD_GAP = CLUB_BASE_BANK + 0x02,
    NOTIFY_KIND_ADAPTER_FAILING = CLUB_BASE_VIVA + 0x01,
    NOTIFY_KIND_INVOICE_UNPAID = CLUB_BASE_INVOICES + 0x01,
    NOTIFY_KIND_STATEMENT_MISSING = CLUB_BASE_BOOKS + 0x01,
    NOTIFY_KIND_FISCAL_MISSING = CLUB_BASE_BOOKS + 0x02,
    NOTIFY_KIND_UNMATCHED = CLUB_BASE_BOOKS + 0x03,
    NOTIFY_KIND_MONTH_OPEN = CLUB_BASE_BOOKS + 0x04,
    NOTIFY_KIND_CLOSED_CHANGED = CLUB_BASE_BOOKS + 0x05,
    NOTIFY_KIND_LABOUR_FINDING = CLUB_BASE_STAFF + 0x01,
    NOTIFY_KIND_SCHEDULE_UNAPPROVED = CLUB_BASE_STAFF + 0x02,
    NOTIFY_KIND_COVERAGE = CLUB_BASE_STAFF + 0x03
} notify_kind_t;

typedef enum { NOTIFY_STATE_OPEN = 1, NOTIFY_STATE_DONE = 2 } notify_state_t;

typedef enum { NOTIFY_SHOW_OPEN = 1, NOTIFY_SHOW_DONE = 2, NOTIFY_SHOW_ALL = 3 } notify_show_t;

typedef enum {
    NOTIFY_REJECT_BAD_FIELD = 1,
    NOTIFY_REJECT_UNKNOWN = 2,
    NOTIFY_REJECT_NOTES_FULL = 3,
    NOTIFY_REJECT_NOT_DONE = 4,
    NOTIFY_REJECT_NO_NOTE = 5,
    NOTIFY_REJECT_NOTE_ORDER = 6,
    NOTIFY_REJECT_NOTE_LENGTH = 7,
    NOTIFY_REJECT_NOTE_DONE = 8
} notify_reject_t;

typedef struct {
    uint16_t kind;
    uint8_t subsystem;
    uint8_t reserved[5];
    int32_t night;
    uint32_t raised_utc;
    uint8_t subject[CLUB_ID_BYTES];
    int64_t amount_cents;
    char title[NOTIFY_TITLE_BYTES];
} notify_raise_t;

typedef struct {
    int64_t raised_utc;
    int64_t amount_cents;
    uint8_t subject[CLUB_ID_BYTES];
    char title[NOTIFY_TITLE_BYTES];
    int32_t night;
    uint16_t kind;
    uint16_t reserved;
} notify_opened_t;

typedef struct {
    uint32_t id;
    uint32_t person;
    int64_t done_utc;
    uint16_t note_len;
    uint8_t reserved[6];
} notify_done_t;

typedef struct {
    uint32_t id;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} notify_rejected_t;

_Static_assert(CLUB_BASE_NOTIFY == 0x0B00, "notify owns the type ids from 0x0B00");
_Static_assert(CLUB_SLICE_NOTIFY == 40, "notify owns the slice ids from 40");
_Static_assert(NOTIFY_RAISE == 0x0B80, "NOTIFY_RAISE is CLUB_BASE_NOTIFY + CLUB_SIGNALS_AT");
_Static_assert(NOTIFY_KIND_PAYMENT_OVERDUE == 0x0C01, "kind value fixed by plan/wave3.md section 8");
_Static_assert(NOTIFY_KIND_CARD_GAP == 0x0C02, "kind value fixed by plan/wave3.md section 8");
_Static_assert(NOTIFY_KIND_ADAPTER_FAILING == 0x0D01, "kind value fixed by plan/wave3.md section 8");
_Static_assert(NOTIFY_KIND_INVOICE_UNPAID == 0x0E01, "kind value fixed by plan/wave3.md section 8");
_Static_assert(NOTIFY_KIND_STATEMENT_MISSING == 0x1001, "kind value fixed by plan/wave4.md section 10");
_Static_assert(NOTIFY_KIND_FISCAL_MISSING == 0x1002, "kind value fixed by plan/wave4.md section 10");
_Static_assert(NOTIFY_KIND_UNMATCHED == 0x1003, "kind value fixed by plan/wave4.md section 10");
_Static_assert(NOTIFY_KIND_MONTH_OPEN == 0x1004, "kind value fixed by plan/wave4.md section 10");
_Static_assert(NOTIFY_KIND_CLOSED_CHANGED == 0x1005, "kind value fixed by plan/wave4.md section 10");
_Static_assert(NOTIFY_KIND_LABOUR_FINDING == 0x0601, "kind value fixed by plan/wave4.md section 10");
_Static_assert(NOTIFY_KIND_SCHEDULE_UNAPPROVED == 0x0602, "kind value fixed by plan/wave4.md section 10");
_Static_assert(NOTIFY_KIND_COVERAGE == 0x0603, "kind value fixed by plan/wave4.md section 10");
_Static_assert(NOTIFY_RANK > CLUB_RANK_SYNC, "notify answers raises from domain and sync reactors");
_Static_assert(NOTIFY_NOTES_SLICE < CLUB_SLICE_NOTIFY + CLUB_SLICES_PER_SUBSYSTEM, "notify uses its own slice ids");

_Static_assert(sizeof(notify_raise_t) == 72, "NOTIFY_RAISE payload is 72 bytes");
_Static_assert(offsetof(notify_raise_t, subsystem) == 2, "notify_raise_t has no implicit padding");
_Static_assert(offsetof(notify_raise_t, reserved) == 3, "notify_raise_t has no implicit padding");
_Static_assert(offsetof(notify_raise_t, night) == 8, "notify_raise_t has no implicit padding");
_Static_assert(offsetof(notify_raise_t, raised_utc) == 12, "notify_raise_t has no implicit padding");
_Static_assert(offsetof(notify_raise_t, subject) == 16, "notify_raise_t has no implicit padding");
_Static_assert(offsetof(notify_raise_t, amount_cents) == 32, "notify_raise_t has no implicit padding");
_Static_assert(offsetof(notify_raise_t, title) == 40, "notify_raise_t has no implicit padding");

_Static_assert(sizeof(notify_opened_t) == 72, "NOTIFY_OPENED payload is 72 bytes");
_Static_assert(offsetof(notify_opened_t, amount_cents) == 8, "notify_opened_t has no implicit padding");
_Static_assert(offsetof(notify_opened_t, subject) == 16, "notify_opened_t has no implicit padding");
_Static_assert(offsetof(notify_opened_t, title) == 32, "notify_opened_t has no implicit padding");
_Static_assert(offsetof(notify_opened_t, night) == 64, "notify_opened_t has no implicit padding");
_Static_assert(offsetof(notify_opened_t, kind) == 68, "notify_opened_t has no implicit padding");
_Static_assert(offsetof(notify_opened_t, reserved) == 70, "notify_opened_t has no implicit padding");

_Static_assert(sizeof(notify_done_t) == 24, "NOTIFY_MARK_DONE and NOTIFY_DONE payloads are 24 bytes");
_Static_assert(offsetof(notify_done_t, person) == 4, "notify_done_t has no implicit padding");
_Static_assert(offsetof(notify_done_t, done_utc) == 8, "notify_done_t has no implicit padding");
_Static_assert(offsetof(notify_done_t, note_len) == 16, "notify_done_t has no implicit padding");
_Static_assert(offsetof(notify_done_t, reserved) == 18, "notify_done_t has no implicit padding");

_Static_assert(sizeof(notify_rejected_t) == 8, "NOTIFY_REJECTED payload is 8 bytes");
_Static_assert(offsetof(notify_rejected_t, command) == 4, "notify_rejected_t has no implicit padding");
_Static_assert(offsetof(notify_rejected_t, reason) == 6, "notify_rejected_t has no implicit padding");
_Static_assert(offsetof(notify_rejected_t, reserved) == 7, "notify_rejected_t has no implicit padding");

_Static_assert(sizeof(textparts_part_t) <= EV_PAYLOAD_BYTES, "a note part fits an event");
_Static_assert(NOTIFY_NOTE_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "the longest note fits textparts");
_Static_assert(NOTIFY_NOTE_MAX <= UINT16_MAX, "a note length fits 16 bits");
_Static_assert(NOTIFY_CAP <= UINT16_MAX, "a notification id fits a 16-bit index slot");
_Static_assert(NOTIFY_INDEX_SLOTS >= 2 * NOTIFY_CAP, "the index stays at most half full");
_Static_assert((NOTIFY_INDEX_SLOTS & (NOTIFY_INDEX_SLOTS - 1)) == 0, "the index size is a power of two");

typedef struct {
    int64_t raised_utc;
    int64_t done_utc;
    int64_t amount_cents;
    uint8_t subject[CLUB_ID_BYTES];
    char title[NOTIFY_TITLE_BYTES];
    int32_t night;
    uint32_t done_by;
    uint16_t kind;
    uint8_t state;
    uint8_t reserved;
    uint16_t note_len;
    uint8_t reserved2[2];
} notify_record_t;

typedef struct {
    notify_record_t records[NOTIFY_CAP];
    uint16_t index[NOTIFY_INDEX_SLOTS];
    uint32_t n_records;
    uint32_t n_open;
    uint32_t n_rejected;
    uint32_t n_ignored;
} notify_slice_t;

typedef struct {
    uint32_t at;
    uint16_t note_len;
    uint8_t assigned;
    uint8_t reserved;
    textparts_state_t state;
} notify_note_ref_t;

typedef struct {
    uint32_t used;
    uint32_t n_ignored;
    notify_note_ref_t refs[NOTIFY_CAP];
    char pool[NOTIFY_NOTE_POOL];
} notify_notes_t;

typedef struct {
    int32_t from_day;
    int32_t to_day;
    uint8_t show;
    uint8_t reserved[3];
} notify_filter_t;

_Static_assert(sizeof(notify_record_t) == 88, "a notification record is 88 bytes");
_Static_assert(offsetof(notify_record_t, done_utc) == 8, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, amount_cents) == 16, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, subject) == 24, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, title) == 40, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, night) == 72, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, done_by) == 76, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, kind) == 80, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, state) == 82, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, reserved) == 83, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, note_len) == 84, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_record_t, reserved2) == 86, "notify_record_t has no implicit padding");
_Static_assert(offsetof(notify_slice_t, index) == 180224, "notify_slice_t has no implicit padding");
_Static_assert(offsetof(notify_slice_t, n_records) == 188416, "notify_slice_t has no implicit padding");
_Static_assert(offsetof(notify_slice_t, n_ignored) == 188428, "notify_slice_t has no implicit padding");
_Static_assert(sizeof(notify_slice_t) == 188432, "the notification slice is 188,432 bytes");
_Static_assert(sizeof(notify_slice_t) <= 262144, "the notification slice keeps the 256 KB guidance");
_Static_assert(sizeof(notify_note_ref_t) == 12, "a note reference is 12 bytes");
_Static_assert(offsetof(notify_note_ref_t, note_len) == 4, "notify_note_ref_t has no implicit padding");
_Static_assert(offsetof(notify_note_ref_t, assigned) == 6, "notify_note_ref_t has no implicit padding");
_Static_assert(offsetof(notify_note_ref_t, reserved) == 7, "notify_note_ref_t has no implicit padding");
_Static_assert(offsetof(notify_note_ref_t, state) == 8, "notify_note_ref_t has no implicit padding");
_Static_assert(offsetof(notify_notes_t, refs) == 8, "notify_notes_t has no implicit padding");
_Static_assert(offsetof(notify_notes_t, pool) == 24584, "notify_notes_t has no implicit padding");
_Static_assert(sizeof(notify_notes_t) == 155656, "the note slice is 155,656 bytes");
_Static_assert(sizeof(notify_notes_t) <= 262144, "the note slice keeps the 256 KB guidance");
_Static_assert(NOTIFY_NOTE_POOL <= UINT32_MAX, "a pool offset fits 32 bits");
_Static_assert(sizeof(notify_filter_t) == 12, "notify_filter_t has no implicit padding");
_Static_assert(offsetof(notify_filter_t, show) == 8, "notify_filter_t has no implicit padding");

extern const ev_type_t notify_types[];
extern const size_t notify_n_types;
extern const club_module_t alerts_module;

void notify_fold(void *slice, const ev_t *event);
void notify_notes_fold(void *slice, const ev_t *event);
void notify_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

bool notify_kind_known(uint16_t kind);
core_str_t notify_kind_words(uint16_t kind);
core_str_t notify_subject_words(uint16_t kind);
bool notify_raise_ok(const notify_raise_t *raise);
bool notify_raise_make(ev_t *out, uint16_t kind, int32_t night, uint32_t raised_utc,
                       const uint8_t subject[CLUB_ID_BYTES], int64_t amount_cents, core_str_t title);

bool notify_raised(const notify_slice_t *slice, uint16_t kind, const uint8_t subject[16]);
const notify_record_t *notify_get(const notify_slice_t *slice, uint32_t notification);
core_str_t notify_title(const notify_record_t *record);
uint32_t notify_count(const notify_slice_t *slice);
uint32_t notify_open_count(const notify_slice_t *slice);
uint32_t notify_free(const notify_slice_t *slice);
size_t notify_list(const notify_slice_t *slice, const notify_filter_t *filter, size_t skip, uint32_t *out,
                   size_t cap, size_t *matched);

core_str_t notify_note(const notify_notes_t *notes, uint32_t notification);
bool notify_note_complete(const notify_notes_t *notes, uint32_t notification);
uint32_t notify_note_room(const notify_notes_t *notes);
#endif
