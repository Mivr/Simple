#ifndef SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_MONEY_LEDGER_SHARED_H
#define SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_MONEY_LEDGER_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    LEDGER_SHARED_ENTRIES_CAP = 6144,
    LEDGER_SHARED_COUNTS_CAP = 512,
    LEDGER_SHARED_VOIDS_CAP = 512,
    LEDGER_SHARED_LINES_CAP = LEDGER_SHARED_ENTRIES_CAP + LEDGER_SHARED_COUNTS_CAP,
    LEDGER_SHARED_TEXT_POOL = 1048576,
    LEDGER_SHARED_COUNTERPARTY_MAX = 32,
    LEDGER_SHARED_NOTE_MAX = 768,
    LEDGER_SHARED_REASON_MAX = 52,
    LEDGER_SHARED_ENTRY_MAX_CENTS = 2000000,
    LEDGER_SHARED_COUNT_MAX_CENTS = 10000000,
    LEDGER_SHARED_DENOMINATIONS = 9,
    LEDGER_SHARED_NIGHT_MIN = 10957,
    LEDGER_SHARED_NIGHT_MAX = 47481,
    LEDGER_SHARED_ORDER_COUNT_BASE = LEDGER_SHARED_ENTRIES_CAP,
    LEDGER_SHARED_DIRECTION_SLOTS = 3,
    LEDGER_SHARED_KIND_SLOTS = 7,
    LEDGER_SHARED_CATEGORY_SLOTS = 11,
    LEDGER_SHARED_STATE_BYTES = 1365024
};

enum { LEDGER_SHARED_IN = 1, LEDGER_SHARED_OUT = 2 };

enum {
    LEDGER_SHARED_KIND_INCOME = 1,
    LEDGER_SHARED_KIND_EXPENSE = 2,
    LEDGER_SHARED_KIND_REFUND = 3,
    LEDGER_SHARED_KIND_TRANSFER = 4,
    LEDGER_SHARED_KIND_CORRECTION = 5,
    LEDGER_SHARED_KIND_OPENING = 6
};

enum {
    LEDGER_SHARED_CATEGORY_OPERATIONS = 1,
    LEDGER_SHARED_CATEGORY_SUPPLIES = 2,
    LEDGER_SHARED_CATEGORY_MATERIALS = 3,
    LEDGER_SHARED_CATEGORY_DELIVERY_HANDLING = 4,
    LEDGER_SHARED_CATEGORY_SUPPLIER_DELIVERY = 5,
    LEDGER_SHARED_CATEGORY_TRANSPORT_WASTE = 6,
    LEDGER_SHARED_CATEGORY_STAFF_ADVANCE = 7,
    LEDGER_SHARED_CATEGORY_OWNER_TRANSFER = 8,
    LEDGER_SHARED_CATEGORY_PASS_THROUGH = 9,
    LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION = 10
};

enum { LEDGER_SHARED_TILL_NONE = 0, LEDGER_SHARED_TILL_DOOR = 1, LEDGER_SHARED_TILL_BAR = 2, LEDGER_SHARED_TILL_BOTH = 3 };

enum {
    LEDGER_SHARED_FLAG_PROVISIONAL = 1,
    LEDGER_SHARED_FLAG_BEFORE_COUNT = 2,
    LEDGER_SHARED_FLAG_FROM_COUNT = 4,
    LEDGER_SHARED_FLAG_IMPORTED = 8,
    LEDGER_SHARED_FLAG_VOIDED = 16
};

enum {
    LEDGER_SHARED_COUNT_HAS_PIECES = 1,
    LEDGER_SHARED_COUNT_SETTLE = 2,
    LEDGER_SHARED_COUNT_PROVISIONAL = 4,
    LEDGER_SHARED_COUNT_IMPORTED = 8
};

enum {
    LEDGER_SHARED_TEXT_NONE = 0,
    LEDGER_SHARED_TEXT_STORED = 1,
    LEDGER_SHARED_TEXT_PARTIAL = 2,
    LEDGER_SHARED_TEXT_NOT_HELD = 3
};

typedef struct money_ledger_shared_record {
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
} money_ledger_shared_record;

typedef struct money_ledger_shared_void {
    uint32_t entry;
    uint32_t voided_by;
    int64_t voided_utc;
    uint32_t replaced_by;
    uint8_t flags;
    uint8_t reserved[3];
} money_ledger_shared_void;

typedef struct money_ledger_shared_count {
    uint32_t count;
    int32_t night;
    int32_t counted_cents;
    uint32_t recorded_by;
    int64_t counted_utc;
    int64_t book_cents;
    uint32_t import_key;
    uint32_t correction_entry;
    int32_t coins_cents;
    uint16_t pieces[LEDGER_SHARED_DENOMINATIONS];
    uint8_t flags;
    uint8_t text_missing;
    uint16_t note_len;
    uint8_t reserved[6];
} money_ledger_shared_count;

typedef struct money_ledger_shared_text {
    uint32_t offset;
    uint16_t note_len;
    uint8_t counterparty_len;
    uint8_t state;
} money_ledger_shared_text;

typedef struct money_ledger_shared_ledger {
    money_ledger_shared_record entries[LEDGER_SHARED_ENTRIES_CAP];
    money_ledger_shared_count counts[LEDGER_SHARED_COUNTS_CAP];
    money_ledger_shared_void voids[LEDGER_SHARED_VOIDS_CAP];
    uint16_t order[LEDGER_SHARED_LINES_CAP];
    money_ledger_shared_text entry_text[LEDGER_SHARED_ENTRIES_CAP];
    money_ledger_shared_text count_text[LEDGER_SHARED_COUNTS_CAP];
    money_ledger_shared_text void_text[LEDGER_SHARED_VOIDS_CAP];
    uint32_t n_entries;
    uint32_t n_counts;
    uint32_t n_voids;
    uint32_t n_rejected;
    uint32_t pool_used;
    uint32_t n_texts_refused;
    uint32_t reserved[2];
    uint8_t pool[LEDGER_SHARED_TEXT_POOL];
} money_ledger_shared_ledger;

typedef struct money_ledger_shared_state {
    money_ledger_shared_ledger ledger;
} money_ledger_shared_state;

typedef struct money_ledger_shared_view {
    uint32_t entry;
    uint32_t count;
    int32_t night;
    uint32_t reserved;
    int64_t balance_cents;
} money_ledger_shared_view;

typedef struct money_ledger_shared_count_view {
    uint32_t count;
    uint32_t previous;
    int64_t book_cents;
    int64_t difference_cents;
    int64_t since_in_cents;
    int64_t since_out_cents;
    uint32_t since_entries;
    uint32_t since_voided;
} money_ledger_shared_count_view;

typedef struct money_ledger_shared_filter {
    int32_t from_night;
    int32_t to_night;
    uint16_t kinds;
    uint16_t categories;
    uint8_t directions;
    uint8_t with_counts;
    uint8_t reserved[2];
} money_ledger_shared_filter;

typedef struct money_ledger_shared_totals {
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
    int64_t cents[LEDGER_SHARED_DIRECTION_SLOTS][LEDGER_SHARED_KIND_SLOTS][LEDGER_SHARED_CATEGORY_SLOTS];
    uint32_t entries[LEDGER_SHARED_DIRECTION_SLOTS][LEDGER_SHARED_KIND_SLOTS][LEDGER_SHARED_CATEGORY_SLOTS];
    uint32_t reserved2;
} money_ledger_shared_totals;

typedef struct money_ledger_shared_page {
    size_t skip;
    size_t cap;
    size_t matched;
} money_ledger_shared_page;

typedef struct money_ledger_shared_range {
    int32_t from_night;
    int32_t to_night;
} money_ledger_shared_range;

typedef struct money_ledger_shared_space {
    uint32_t entries_free;
    uint32_t counts_free;
    uint32_t voids_free;
    uint32_t text_free;
} money_ledger_shared_space;

_Static_assert(sizeof(money_ledger_shared_record) == 32, "an entry record is 32 bytes");
_Static_assert(offsetof(money_ledger_shared_record, recorded_utc) == 16, "money_ledger_shared_record has no padding");
_Static_assert(offsetof(money_ledger_shared_record, direction) == 24, "money_ledger_shared_record has no padding");
_Static_assert(offsetof(money_ledger_shared_record, flags) == 28, "money_ledger_shared_record has no padding");
_Static_assert(sizeof(money_ledger_shared_void) == 24, "a void record is 24 bytes");
_Static_assert(offsetof(money_ledger_shared_void, voided_utc) == 8, "money_ledger_shared_void has no padding");
_Static_assert(offsetof(money_ledger_shared_void, replaced_by) == 16, "money_ledger_shared_void has no padding");
_Static_assert(sizeof(money_ledger_shared_count) == 72, "a count record is 72 bytes");
_Static_assert(offsetof(money_ledger_shared_count, counted_utc) == 16, "money_ledger_shared_count has no padding");
_Static_assert(offsetof(money_ledger_shared_count, book_cents) == 24, "money_ledger_shared_count has no padding");
_Static_assert(offsetof(money_ledger_shared_count, pieces) == 44, "money_ledger_shared_count has no padding");
_Static_assert(offsetof(money_ledger_shared_count, flags) == 62, "money_ledger_shared_count has no padding");
_Static_assert(offsetof(money_ledger_shared_count, note_len) == 64, "money_ledger_shared_count has no padding");
_Static_assert(sizeof(money_ledger_shared_text) == 8, "a text reference is 8 bytes");
_Static_assert(offsetof(money_ledger_shared_ledger, counts) == 196608, "money_ledger_shared_ledger has no padding");
_Static_assert(offsetof(money_ledger_shared_ledger, voids) == 233472, "money_ledger_shared_ledger has no padding");
_Static_assert(offsetof(money_ledger_shared_ledger, order) == 245760, "money_ledger_shared_ledger has no padding");
_Static_assert(offsetof(money_ledger_shared_ledger, entry_text) == 259072, "money_ledger_shared_ledger has no padding");
_Static_assert(offsetof(money_ledger_shared_ledger, n_entries) == 316416, "money_ledger_shared_ledger has no padding");
_Static_assert(offsetof(money_ledger_shared_ledger, pool) == 316448, "money_ledger_shared_ledger has no padding");
_Static_assert(sizeof(money_ledger_shared_ledger) == LEDGER_SHARED_STATE_BYTES, "the ledger state is 1,365,024 bytes");
_Static_assert(sizeof(money_ledger_shared_state) == LEDGER_SHARED_STATE_BYTES, "the module state is the ledger state");
_Static_assert(sizeof(money_ledger_shared_view) == 24, "money_ledger_shared_view has no padding");
_Static_assert(sizeof(money_ledger_shared_count_view) == 48, "money_ledger_shared_count_view has no padding");
_Static_assert(sizeof(money_ledger_shared_filter) == 16, "money_ledger_shared_filter has no padding");
_Static_assert(offsetof(money_ledger_shared_totals, cents) == 72, "money_ledger_shared_totals has no padding");
_Static_assert(offsetof(money_ledger_shared_totals, entries) == 1920, "money_ledger_shared_totals has no padding");
_Static_assert(sizeof(money_ledger_shared_totals) == 2848, "money_ledger_shared_totals has no padding");
_Static_assert(sizeof(money_ledger_shared_space) == 16, "money_ledger_shared_space has no padding");
_Static_assert(LEDGER_SHARED_ENTRIES_CAP == MONEY_ENTRIES_CAP && LEDGER_SHARED_COUNTS_CAP == MONEY_COUNTS_CAP,
               "the entry and count tables of the catalog");
_Static_assert(LEDGER_SHARED_VOIDS_CAP == MONEY_VOIDS_CAP, "the void table of the catalog");
_Static_assert(LEDGER_SHARED_COUNTERPARTY_MAX == MONEY_COUNTERPARTY_MAX && LEDGER_SHARED_NOTE_MAX == MONEY_NOTE_MAX,
               "the text limits of the catalog");
_Static_assert(LEDGER_SHARED_REASON_MAX == MONEY_REASON_MAX, "the reason limit of the catalog");
_Static_assert(LEDGER_SHARED_ENTRY_MAX_CENTS == MONEY_ENTRY_MAX_CENTS, "the entry amount of the catalog");
_Static_assert(LEDGER_SHARED_COUNT_MAX_CENTS == MONEY_COUNT_MAX_CENTS, "the count amount of the catalog");
_Static_assert(LEDGER_SHARED_DENOMINATIONS == MONEY_DENOMINATIONS, "the denominations of the catalog");
_Static_assert(LEDGER_SHARED_NIGHT_MIN == MONEY_NIGHT_MIN && LEDGER_SHARED_NIGHT_MAX == MONEY_NIGHT_MAX,
               "the night range of the catalog");
_Static_assert(LEDGER_SHARED_LINES_CAP <= UINT16_MAX, "an order reference fits 16 bits");
_Static_assert(LEDGER_SHARED_NOTE_MAX <= UINT16_MAX, "a note length fits 16 bits");
_Static_assert(LEDGER_SHARED_COUNTERPARTY_MAX <= UINT8_MAX, "a counterparty length fits 8 bits");

extern const ev_module money_ledger_shared_module;
extern const int32_t money_ledger_shared_denomination_cents[LEDGER_SHARED_DENOMINATIONS];

core_str_t money_ledger_shared_kind_name(uint8_t kind);
bool money_ledger_shared_kind_from_name(core_str_t name, uint8_t *kind);
core_str_t money_ledger_shared_category_name(uint8_t category);
bool money_ledger_shared_category_from_name(core_str_t name, uint8_t *category);
uint8_t money_ledger_shared_default_category(uint8_t kind);
bool money_ledger_shared_combination_ok(uint8_t direction, uint8_t kind, uint8_t category, uint8_t till);

const money_ledger_shared_record *money_ledger_shared_entry(const money_ledger_shared_ledger *ledger, uint32_t entry);
const money_ledger_shared_count *money_ledger_shared_count_of(const money_ledger_shared_ledger *ledger, uint32_t count);
const money_ledger_shared_void *money_ledger_shared_void_of(const money_ledger_shared_ledger *ledger, uint32_t entry);
uint32_t money_ledger_shared_replaced_entry(const money_ledger_shared_ledger *ledger, uint32_t entry);
uint32_t money_ledger_shared_corrected_count(const money_ledger_shared_ledger *ledger, uint32_t entry);
uint32_t money_ledger_shared_imported_entry(const money_ledger_shared_ledger *ledger, int32_t night, uint32_t import_key);
uint32_t money_ledger_shared_imported_count(const money_ledger_shared_ledger *ledger, int32_t night, uint32_t import_key);

core_str_t money_ledger_shared_counterparty(const money_ledger_shared_ledger *ledger, uint32_t entry);
core_str_t money_ledger_shared_note(const money_ledger_shared_ledger *ledger, uint32_t entry);
uint16_t money_ledger_shared_note_len(const money_ledger_shared_ledger *ledger, uint32_t entry);
bool money_ledger_shared_note_complete(const money_ledger_shared_ledger *ledger, uint32_t entry);
bool money_ledger_shared_note_missing(const money_ledger_shared_ledger *ledger, uint32_t entry);
core_str_t money_ledger_shared_count_note(const money_ledger_shared_ledger *ledger, uint32_t count);
bool money_ledger_shared_count_note_complete(const money_ledger_shared_ledger *ledger, uint32_t count);
bool money_ledger_shared_count_note_missing(const money_ledger_shared_ledger *ledger, uint32_t count);
core_str_t money_ledger_shared_void_reason(const money_ledger_shared_ledger *ledger, uint32_t entry);

int64_t money_ledger_shared_balance(const money_ledger_shared_ledger *ledger);
int64_t money_ledger_shared_balance_after(const money_ledger_shared_ledger *ledger, int32_t night);
int32_t money_ledger_shared_last_night(const money_ledger_shared_ledger *ledger);
size_t money_ledger_shared_lines(const money_ledger_shared_ledger *ledger, const money_ledger_shared_filter *filter,
                                 money_ledger_shared_page *page, money_ledger_shared_view *rows);

uint32_t money_ledger_shared_last_count(const money_ledger_shared_ledger *ledger, int32_t up_to_night);
bool money_ledger_shared_count_view_of(const money_ledger_shared_ledger *ledger, uint32_t count,
                                       money_ledger_shared_count_view *out);
size_t money_ledger_shared_counts_between(const money_ledger_shared_ledger *ledger, const money_ledger_shared_range *range,
                                          money_ledger_shared_page *page, money_ledger_shared_count_view *rows);

bool money_ledger_shared_totals_of(const money_ledger_shared_ledger *ledger, int32_t from_night, int32_t to_night,
                                   money_ledger_shared_totals *out);
int64_t money_ledger_shared_till_cash(const money_ledger_shared_ledger *ledger, int32_t night);
uint32_t money_ledger_shared_till_entry(const money_ledger_shared_ledger *ledger, int32_t night);
bool money_ledger_shared_space_of(const money_ledger_shared_ledger *ledger, money_ledger_shared_space *out);

int64_t money_ledger_shared_balance_before(const money_ledger_shared_ledger *ledger, uint32_t index);
uint32_t money_ledger_shared_entry_position(const money_ledger_shared_ledger *ledger, int32_t night, uint8_t flags,
                                            uint32_t entry);
uint32_t money_ledger_shared_count_position(const money_ledger_shared_ledger *ledger, int32_t night);
bool money_ledger_shared_count_follows(const money_ledger_shared_ledger *ledger, uint32_t position);
int32_t money_ledger_shared_last_night_not_voided(const money_ledger_shared_ledger *ledger);

#endif
