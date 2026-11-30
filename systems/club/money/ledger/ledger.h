#ifndef LEDGER_H
#define LEDGER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    LEDGER_ENTRIES_CAP = 6144,
    LEDGER_COUNTS_CAP = 512,
    LEDGER_VOIDS_CAP = 512,
    LEDGER_LINES_CAP = LEDGER_ENTRIES_CAP + LEDGER_COUNTS_CAP,
    LEDGER_TEXT_POOL = 1048576,
    LEDGER_COUNTERPARTY_MAX = 32,
    LEDGER_NOTE_MAX = 768,
    LEDGER_REASON_MAX = 52,
    LEDGER_ENTRY_MAX_CENTS = 2000000,
    LEDGER_COUNT_MAX_CENTS = 10000000,
    LEDGER_PIECES_MAX = 9999,
    LEDGER_DENOMINATIONS = 9,
    LEDGER_NIGHT_MIN = 10957,
    LEDGER_NIGHT_MAX = 47481,
    LEDGER_MAX_EMIT = 2,
    LEDGER_TYPE_VERSION = 1,
    LEDGER_IDS_AT = 0x20,
    LEDGER_SLICE = CLUB_SLICE_MONEY + 2,
    LEDGER_TEXTS_SLICE = CLUB_SLICE_MONEY + 3
};

enum {
    LEDGER_ADD_ENTRY = CLUB_BASE_MONEY + CLUB_COMMANDS_AT + LEDGER_IDS_AT,
    LEDGER_PUT_TEXT,
    LEDGER_VOID_ENTRY,
    LEDGER_RECORD_COUNT,
    LEDGER_PUT_IMPORTED_ENTRY,
    LEDGER_PUT_IMPORTED_COUNT,
    LEDGER_ENTRY_ADDED = CLUB_BASE_MONEY + CLUB_FACTS_AT + LEDGER_IDS_AT,
    LEDGER_TEXT_SET,
    LEDGER_ENTRY_VOIDED,
    LEDGER_COUNT_RECORDED,
    LEDGER_REJECTED
};

typedef enum { LEDGER_IN = 1, LEDGER_OUT = 2 } ledger_direction_t;

typedef enum {
    LEDGER_KIND_INCOME = 1,
    LEDGER_KIND_EXPENSE = 2,
    LEDGER_KIND_REFUND = 3,
    LEDGER_KIND_TRANSFER = 4,
    LEDGER_KIND_CORRECTION = 5,
    LEDGER_KIND_OPENING = 6
} ledger_kind_t;

typedef enum {
    LEDGER_CATEGORY_OPERATIONS = 1,
    LEDGER_CATEGORY_SUPPLIES = 2,
    LEDGER_CATEGORY_MATERIALS = 3,
    LEDGER_CATEGORY_DELIVERY_HANDLING = 4,
    LEDGER_CATEGORY_SUPPLIER_DELIVERY = 5,
    LEDGER_CATEGORY_TRANSPORT_WASTE = 6,
    LEDGER_CATEGORY_STAFF_ADVANCE = 7,
    LEDGER_CATEGORY_OWNER_TRANSFER = 8,
    LEDGER_CATEGORY_PASS_THROUGH = 9,
    LEDGER_CATEGORY_COUNT_RECONCILIATION = 10
} ledger_category_t;

typedef enum { LEDGER_TILL_NONE = 0, LEDGER_TILL_DOOR = 1, LEDGER_TILL_BAR = 2, LEDGER_TILL_BOTH = 3 } ledger_till_t;

enum { LEDGER_DIRECTION_SLOTS = 3, LEDGER_KIND_SLOTS = 7, LEDGER_CATEGORY_SLOTS = 11 };

enum {
    LEDGER_FLAG_PROVISIONAL = 1,
    LEDGER_FLAG_BEFORE_COUNT = 2,
    LEDGER_FLAG_FROM_COUNT = 4,
    LEDGER_FLAG_IMPORTED = 8,
    LEDGER_FLAG_VOIDED = 16
};

enum {
    LEDGER_COUNT_HAS_PIECES = 1,
    LEDGER_COUNT_SETTLE = 2,
    LEDGER_COUNT_PROVISIONAL = 4,
    LEDGER_COUNT_IMPORTED = 8
};

enum {
    LEDGER_TEXT_ENTRY_NOTE = 1,
    LEDGER_TEXT_COUNT_NOTE = 2,
    LEDGER_TEXT_IMPORTED_ENTRY_NOTE = 3,
    LEDGER_TEXT_IMPORTED_COUNT_NOTE = 4
};

enum { LEDGER_ORDER_COUNT_BASE = LEDGER_ENTRIES_CAP };

typedef enum {
    LEDGER_REJECT_BAD_FIELD = 1,
    LEDGER_REJECT_BAD_NIGHT = 2,
    LEDGER_REJECT_BAD_AMOUNT = 3,
    LEDGER_REJECT_UNKNOWN = 4,
    LEDGER_REJECT_ALREADY_VOIDED = 5,
    LEDGER_REJECT_NOT_VOIDED = 6,
    LEDGER_REJECT_ALREADY_REPLACED = 7,
    LEDGER_REJECT_BEFORE_COUNT = 8,
    LEDGER_REJECT_COUNT_NOT_LAST = 9,
    LEDGER_REJECT_NOT_EMPTY = 10,
    LEDGER_REJECT_IMPORT_CHANGED = 11,
    LEDGER_REJECT_FULL = 12,
    LEDGER_REJECT_TEXTS_FULL = 13,
    LEDGER_REJECT_TEXT_ORDER = 14,
    LEDGER_REJECT_TEXT_DONE = 15
} ledger_reject_t;

typedef struct {
    uint32_t entry;
    int32_t night;
    int32_t amount_cents;
    uint32_t recorded_by;
    int64_t recorded_utc;
    uint32_t import_key;
    uint32_t replaces;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint8_t flags;
    uint8_t reserved;
    uint16_t note_len;
    char counterparty[LEDGER_COUNTERPARTY_MAX];
} ledger_entry_t;

typedef struct {
    uint32_t entry;
    uint32_t voided_by;
    int64_t voided_utc;
    uint16_t number;
    uint8_t flags;
    uint8_t reason_len;
    char reason[LEDGER_REASON_MAX];
} ledger_void_t;

typedef struct {
    uint32_t count;
    int32_t night;
    int32_t counted_cents;
    uint32_t recorded_by;
    int64_t counted_utc;
    int64_t book_cents;
    uint32_t import_key;
    uint32_t correction_entry;
    int32_t coins_cents;
    uint16_t pieces[LEDGER_DENOMINATIONS];
    uint8_t flags;
    uint8_t reserved;
    uint16_t note_len;
    uint8_t reserved2[6];
} ledger_count_t;

typedef struct {
    uint32_t id;
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t import_key;
} ledger_rejected_t;

_Static_assert(sizeof(ledger_entry_t) == 72, "the entry payloads are 72 bytes");
_Static_assert(offsetof(ledger_entry_t, night) == 4, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, amount_cents) == 8, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, recorded_by) == 12, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, recorded_utc) == 16, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, import_key) == 24, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, replaces) == 28, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, direction) == 32, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, kind) == 33, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, category) == 34, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, till) == 35, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, flags) == 36, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, reserved) == 37, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, note_len) == 38, "ledger_entry_t has no implicit padding");
_Static_assert(offsetof(ledger_entry_t, counterparty) == 40, "ledger_entry_t has no implicit padding");
_Static_assert(sizeof(ledger_void_t) == 72, "the void payloads are 72 bytes");
_Static_assert(offsetof(ledger_void_t, voided_by) == 4, "ledger_void_t has no implicit padding");
_Static_assert(offsetof(ledger_void_t, voided_utc) == 8, "ledger_void_t has no implicit padding");
_Static_assert(offsetof(ledger_void_t, number) == 16, "ledger_void_t has no implicit padding");
_Static_assert(offsetof(ledger_void_t, flags) == 18, "ledger_void_t has no implicit padding");
_Static_assert(offsetof(ledger_void_t, reason_len) == 19, "ledger_void_t has no implicit padding");
_Static_assert(offsetof(ledger_void_t, reason) == 20, "ledger_void_t has no implicit padding");
_Static_assert(sizeof(ledger_count_t) == 72, "the count payloads are 72 bytes");
_Static_assert(offsetof(ledger_count_t, night) == 4, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, counted_cents) == 8, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, recorded_by) == 12, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, counted_utc) == 16, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, book_cents) == 24, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, import_key) == 32, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, correction_entry) == 36, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, coins_cents) == 40, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, pieces) == 44, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, flags) == 62, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, reserved) == 63, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, note_len) == 64, "ledger_count_t has no implicit padding");
_Static_assert(offsetof(ledger_count_t, reserved2) == 66, "ledger_count_t has no implicit padding");
_Static_assert(sizeof(ledger_rejected_t) == 16, "LEDGER_REJECTED payload is 16 bytes");
_Static_assert(offsetof(ledger_rejected_t, night) == 4, "ledger_rejected_t has no implicit padding");
_Static_assert(offsetof(ledger_rejected_t, command) == 8, "ledger_rejected_t has no implicit padding");
_Static_assert(offsetof(ledger_rejected_t, reason) == 10, "ledger_rejected_t has no implicit padding");
_Static_assert(offsetof(ledger_rejected_t, field) == 11, "ledger_rejected_t has no implicit padding");
_Static_assert(offsetof(ledger_rejected_t, import_key) == 12, "ledger_rejected_t has no implicit padding");
_Static_assert(sizeof(ledger_entry_t) <= EV_PAYLOAD_BYTES, "every payload fits an event");
_Static_assert(sizeof(textparts_part_t) <= EV_PAYLOAD_BYTES, "a text part fits an event");

typedef struct {
    int32_t night;
    int32_t amount_cents;
    uint32_t recorded_by;
    uint32_t import_key;
    int64_t recorded_utc;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint8_t flags;
    uint8_t reserved[3];
} ledger_record_t;

typedef struct {
    uint32_t entry;
    uint32_t voided_by;
    int64_t voided_utc;
    uint32_t replaced_by;
    uint8_t flags;
    uint8_t reserved[3];
} ledger_void_record_t;

typedef struct {
    ledger_record_t entries[LEDGER_ENTRIES_CAP];
    ledger_count_t counts[LEDGER_COUNTS_CAP];
    ledger_void_record_t voids[LEDGER_VOIDS_CAP];
    uint16_t order[LEDGER_LINES_CAP];
    uint32_t n_entries;
    uint32_t n_counts;
    uint32_t n_voids;
    uint32_t n_rejected;
} ledger_slice_t;

typedef struct {
    uint32_t at;
    textparts_state_t state;
    uint16_t note_len;
    uint8_t counterparty_len;
    uint8_t assigned;
} ledger_text_ref_t;

typedef struct {
    uint32_t at;
    uint8_t len;
    uint8_t assigned;
    uint8_t reserved[2];
} ledger_reason_ref_t;

typedef struct {
    uint32_t used;
    uint32_t n_refused;
    uint32_t reserved[2];
    ledger_text_ref_t entries[LEDGER_ENTRIES_CAP];
    ledger_text_ref_t counts[LEDGER_COUNTS_CAP];
    ledger_reason_ref_t voids[LEDGER_VOIDS_CAP];
    uint8_t pool[LEDGER_TEXT_POOL];
} ledger_texts_t;

_Static_assert(sizeof(ledger_record_t) == 32, "an entry record is 32 bytes");
_Static_assert(offsetof(ledger_record_t, recorded_utc) == 16, "ledger_record_t has no implicit padding");
_Static_assert(offsetof(ledger_record_t, direction) == 24, "ledger_record_t has no implicit padding");
_Static_assert(offsetof(ledger_record_t, flags) == 28, "ledger_record_t has no implicit padding");
_Static_assert(offsetof(ledger_record_t, reserved) == 29, "ledger_record_t has no implicit padding");
_Static_assert(sizeof(ledger_void_record_t) == 24, "a void record is 24 bytes");
_Static_assert(offsetof(ledger_void_record_t, voided_utc) == 8, "ledger_void_record_t has no implicit padding");
_Static_assert(offsetof(ledger_void_record_t, replaced_by) == 16, "ledger_void_record_t has no implicit padding");
_Static_assert(offsetof(ledger_void_record_t, flags) == 20, "ledger_void_record_t has no implicit padding");
_Static_assert(offsetof(ledger_slice_t, counts) == 196608, "ledger_slice_t has no implicit padding");
_Static_assert(offsetof(ledger_slice_t, voids) == 233472, "ledger_slice_t has no implicit padding");
_Static_assert(offsetof(ledger_slice_t, order) == 245760, "ledger_slice_t has no implicit padding");
_Static_assert(offsetof(ledger_slice_t, n_entries) == 259072, "ledger_slice_t has no implicit padding");
_Static_assert(sizeof(ledger_slice_t) == 259088, "the ledger slice is 259,088 bytes");
_Static_assert(sizeof(ledger_slice_t) <= 262144, "the ledger slice keeps the 256 KB guidance");
_Static_assert(LEDGER_LINES_CAP <= 65536, "an order reference fits 16 bits");
_Static_assert(sizeof(ledger_text_ref_t) == 12, "a text reference is 12 bytes");
_Static_assert(offsetof(ledger_text_ref_t, state) == 4, "ledger_text_ref_t has no implicit padding");
_Static_assert(offsetof(ledger_text_ref_t, note_len) == 8, "ledger_text_ref_t has no implicit padding");
_Static_assert(offsetof(ledger_text_ref_t, counterparty_len) == 10, "ledger_text_ref_t has no implicit padding");
_Static_assert(offsetof(ledger_text_ref_t, assigned) == 11, "ledger_text_ref_t has no implicit padding");
_Static_assert(sizeof(ledger_reason_ref_t) == 8, "a reason reference is 8 bytes");
_Static_assert(offsetof(ledger_texts_t, entries) == 16, "ledger_texts_t has no implicit padding");
_Static_assert(offsetof(ledger_texts_t, counts) == 73744, "ledger_texts_t has no implicit padding");
_Static_assert(offsetof(ledger_texts_t, voids) == 79888, "ledger_texts_t has no implicit padding");
_Static_assert(offsetof(ledger_texts_t, pool) == 83984, "ledger_texts_t has no implicit padding");
_Static_assert(sizeof(ledger_texts_t) == 1132560, "the ledger text slice is 1,132,560 bytes");
_Static_assert(LEDGER_NOTE_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "the longest note fits textparts");
_Static_assert(LEDGER_NOTE_MAX <= UINT16_MAX, "a note length fits 16 bits");
_Static_assert(LEDGER_COUNTERPARTY_MAX <= UINT8_MAX, "a counterparty length fits 8 bits");
_Static_assert(LEDGER_REASON_MAX <= UINT8_MAX, "a reason length fits 8 bits");
_Static_assert(LEDGER_VOIDS_CAP <= UINT16_MAX, "a void number fits 16 bits");
_Static_assert(LEDGER_TEXT_POOL <= UINT32_MAX, "a pool offset fits 32 bits");

typedef struct {
    uint32_t entry;
    uint32_t count;
    int32_t night;
    uint32_t reserved;
    int64_t balance_cents;
} ledger_view_t;

typedef struct {
    uint32_t count;
    uint32_t previous;
    int64_t book_cents;
    int64_t difference_cents;
    int64_t since_in_cents;
    int64_t since_out_cents;
    uint32_t since_entries;
    uint32_t since_voided;
} ledger_count_view_t;

typedef struct {
    int32_t from_night;
    int32_t to_night;
    uint16_t kinds;
    uint16_t categories;
    uint8_t directions;
    uint8_t with_counts;
    uint8_t reserved[2];
} ledger_filter_t;

typedef struct {
    int32_t from_night;
    int32_t to_night;
    int64_t opening_cents;
    int64_t closing_cents;
    int64_t in_cents;
    int64_t out_cents;
    int64_t till_cents;
    uint32_t in_entries;
    uint32_t out_entries;
    uint32_t voided;
    uint32_t till_entries;
    uint32_t counts;
    uint32_t reserved;
    int64_t cents[LEDGER_DIRECTION_SLOTS][LEDGER_KIND_SLOTS][LEDGER_CATEGORY_SLOTS];
    uint32_t entries[LEDGER_DIRECTION_SLOTS][LEDGER_KIND_SLOTS][LEDGER_CATEGORY_SLOTS];
    uint32_t reserved2;
} ledger_totals_t;

typedef struct {
    uint32_t entries_free;
    uint32_t counts_free;
    uint32_t voids_free;
    uint32_t text_free;
} ledger_space_t;

_Static_assert(sizeof(ledger_view_t) == 24, "ledger_view_t has no implicit padding");
_Static_assert(offsetof(ledger_view_t, balance_cents) == 16, "ledger_view_t has no implicit padding");
_Static_assert(sizeof(ledger_count_view_t) == 48, "ledger_count_view_t has no implicit padding");
_Static_assert(offsetof(ledger_count_view_t, since_entries) == 40, "ledger_count_view_t has no implicit padding");
_Static_assert(sizeof(ledger_filter_t) == 16, "ledger_filter_t has no implicit padding");
_Static_assert(offsetof(ledger_filter_t, directions) == 12, "ledger_filter_t has no implicit padding");
_Static_assert(offsetof(ledger_totals_t, cents) == 72, "ledger_totals_t has no implicit padding");
_Static_assert(offsetof(ledger_totals_t, entries) == 1920, "ledger_totals_t has no implicit padding");
_Static_assert(sizeof(ledger_totals_t) == 2848, "ledger_totals_t has no implicit padding");
_Static_assert(sizeof(ledger_space_t) == 16, "ledger_space_t has no implicit padding");
_Static_assert(LEDGER_CATEGORY_COUNT_RECONCILIATION < 16, "a category filter bit fits 16 bits");

extern const int32_t ledger_denomination_cents[LEDGER_DENOMINATIONS];

extern const ev_type_t ledger_types[];
extern const size_t ledger_n_types;
extern const club_module_t ledger_module;

void ledger_fold(void *slice, const ev_t *event);
void ledger_texts_fold(void *slice, const ev_t *event);
void ledger_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

core_str_t ledger_kind_name(uint8_t kind);
bool ledger_kind_from_name(core_str_t name, uint8_t *kind);
core_str_t ledger_category_name(uint8_t category);
bool ledger_category_from_name(core_str_t name, uint8_t *category);
uint8_t ledger_default_category(uint8_t kind);
bool ledger_combination_ok(uint8_t direction, uint8_t kind, uint8_t category, uint8_t till);

const ledger_record_t *ledger_entry(const ledger_slice_t *ledger, uint32_t entry);
const ledger_count_t *ledger_count(const ledger_slice_t *ledger, uint32_t count);
const ledger_void_record_t *ledger_void(const ledger_slice_t *ledger, uint32_t entry);
uint32_t ledger_replaced_entry(const ledger_slice_t *ledger, uint32_t entry);
uint32_t ledger_corrected_count(const ledger_slice_t *ledger, uint32_t entry);
uint32_t ledger_imported_entry(const ledger_slice_t *ledger, int32_t night, uint32_t import_key);
uint32_t ledger_imported_count(const ledger_slice_t *ledger, int32_t night, uint32_t import_key);

core_str_t ledger_counterparty(const ledger_texts_t *texts, uint32_t entry);
core_str_t ledger_note(const ledger_texts_t *texts, uint32_t entry);
bool ledger_note_complete(const ledger_texts_t *texts, uint32_t entry);
core_str_t ledger_count_note(const ledger_texts_t *texts, uint32_t count);
bool ledger_count_note_complete(const ledger_texts_t *texts, uint32_t count);
core_str_t ledger_void_reason(const ledger_slice_t *ledger, const ledger_texts_t *texts, uint32_t entry);

int64_t ledger_balance(const ledger_slice_t *ledger);
int64_t ledger_balance_after(const ledger_slice_t *ledger, int32_t night);
int32_t ledger_last_night(const ledger_slice_t *ledger);
size_t ledger_lines(const ledger_slice_t *ledger, const ledger_filter_t *filter, size_t skip, ledger_view_t *out,
                    size_t cap, size_t *matched);

uint32_t ledger_last_count(const ledger_slice_t *ledger, int32_t up_to_night);
bool ledger_count_view(const ledger_slice_t *ledger, uint32_t count, ledger_count_view_t *out);
size_t ledger_counts_between(const ledger_slice_t *ledger, int32_t from_night, int32_t to_night, size_t skip,
                             ledger_count_view_t *out, size_t cap, size_t *matched);

bool ledger_totals(const ledger_slice_t *ledger, int32_t from_night, int32_t to_night, ledger_totals_t *out);
int64_t ledger_till_cash(const ledger_slice_t *ledger, int32_t night);
uint32_t ledger_till_entry(const ledger_slice_t *ledger, int32_t night);
bool ledger_space(const ledger_slice_t *ledger, const ledger_texts_t *texts, ledger_space_t *out);
#endif
