#ifndef SYSTEMS_MONEY_MONEY_CATALOG_MONEY_CATALOG_H
#define SYSTEMS_MONEY_MONEY_CATALOG_MONEY_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    MONEY_SCOPE = 1,
    MONEY_SALES_PUT_RECEIPT = MONEY_SCOPE * EV_SCOPE_KINDS + 0,
    MONEY_SALES_PUT_TAKEN_UP_TO = MONEY_SCOPE * EV_SCOPE_KINDS + 1,
    MONEY_SALES_RECEIPT_SET = MONEY_SCOPE * EV_SCOPE_KINDS + 2,
    MONEY_SALES_NIGHT_TOTALS_SET = MONEY_SCOPE * EV_SCOPE_KINDS + 3,
    MONEY_SALES_NIGHT_TOTALS_DROPPED = MONEY_SCOPE * EV_SCOPE_KINDS + 4,
    MONEY_SALES_TAKEN_UP_TO = MONEY_SCOPE * EV_SCOPE_KINDS + 5,
    MONEY_SALES_REJECTED = MONEY_SCOPE * EV_SCOPE_KINDS + 6,
    MONEY_SALES_NIGHT_FIGURES = MONEY_SCOPE * EV_SCOPE_KINDS + 7,
    MONEY_FORECAST_PUT = MONEY_SCOPE * EV_SCOPE_KINDS + 8,
    MONEY_FORECAST_SET = MONEY_SCOPE * EV_SCOPE_KINDS + 9,
    MONEY_FORECAST_CLEARED = MONEY_SCOPE * EV_SCOPE_KINDS + 10,
    MONEY_FORECAST_REJECTED = MONEY_SCOPE * EV_SCOPE_KINDS + 11,
    MONEY_LEDGER_ADD = MONEY_SCOPE * EV_SCOPE_KINDS + 12,
    MONEY_LEDGER_VOID = MONEY_SCOPE * EV_SCOPE_KINDS + 13,
    MONEY_LEDGER_COUNT = MONEY_SCOPE * EV_SCOPE_KINDS + 14,
    MONEY_LEDGER_ENTRY_ADDED = MONEY_SCOPE * EV_SCOPE_KINDS + 15,
    MONEY_LEDGER_ENTRY_VOIDED = MONEY_SCOPE * EV_SCOPE_KINDS + 16,
    MONEY_LEDGER_COUNT_RECORDED = MONEY_SCOPE * EV_SCOPE_KINDS + 17,
    MONEY_LEDGER_REJECTED = MONEY_SCOPE * EV_SCOPE_KINDS + 18,
    MONEY_ANSWERED_MONEY = MONEY_SCOPE * EV_SCOPE_KINDS + 19,
    MONEY_ANSWERED_CASH_BOOKS = MONEY_SCOPE * EV_SCOPE_KINDS + 20,
    MONEY_ANSWERED_CASH_WRITE = MONEY_SCOPE * EV_SCOPE_KINDS + 21,
    MONEY_IMPORTED_CALL = MONEY_SCOPE * EV_SCOPE_KINDS + 22,
    MONEY_CLOCK_TICK = MONEY_SCOPE * EV_SCOPE_KINDS + 23,
    MONEY_CALL_ASKED = MONEY_SCOPE * EV_SCOPE_KINDS + 24,
    MONEY_CALL_REPLY = MONEY_SCOPE * EV_SCOPE_KINDS + 25,
    MONEY_DECLARE_ROW = MONEY_SCOPE * EV_SCOPE_KINDS + 26,
    MONEY_CLOCK_WAKE = MONEY_SCOPE * EV_SCOPE_KINDS + 27
};

enum { MONEY_ENTRIES = 28, MONEY_OWN_ENTRIES = 23, MONEY_LIBRARIES = 3 };

enum {
    MONEY_TOOL_GET_NIGHT_INCOME = 0,
    MONEY_TOOL_LIST_INCOME = 1,
    MONEY_TOOL_SET_NIGHT_FORECAST = 2,
    MONEY_TOOL_LIST_CASH_LEDGER = 3,
    MONEY_TOOL_GET_CASH_BALANCE = 4,
    MONEY_TOOL_GET_CASH_SUMMARY = 5,
    MONEY_TOOL_LIST_CASH_COUNTS = 6,
    MONEY_TOOL_ADD_CASH_ENTRY = 7,
    MONEY_TOOL_VOID_CASH_ENTRY = 8,
    MONEY_TOOL_RECORD_CASH_COUNT = 9,
    MONEY_TOOL_BOOK_TILL_CASH = 10,
    MONEY_TOOLS_OF_MONEY = 3,
    MONEY_TOOLS = 11
};

enum {
    MONEY_NIGHT_MIN = 10957,
    MONEY_NIGHT_MAX = 47481,
    MONEY_DAY_SECONDS = 86400,
    MONEY_NIGHT_START_UTC_S = 36000,
    MONEY_RECEIPT_MAX_CENTS = 10000000,
    MONEY_NIGHT_MAX_CENTS = 100000000,
    MONEY_FORECAST_MAX_CENTS = 100000000,
    MONEY_FORECAST_HAS_ALL = 15,
    MONEY_NIGHT_HOURS = 24,
    MONEY_FIGURE_HOURS = 48,
    MONEY_LIST_OFFSET_MAX = 62,
    MONEY_ANSWERED_TEXT_MAX = 4096
};

enum {
    MONEY_ENTRIES_CAP = 6144,
    MONEY_COUNTS_CAP = 512,
    MONEY_VOIDS_CAP = 512,
    MONEY_COUNTERPARTY_MAX = 32,
    MONEY_NOTE_MAX = 768,
    MONEY_ENTRY_TEXT_MAX = 800,
    MONEY_REASON_MAX = 52,
    MONEY_ENTRY_MAX_CENTS = 2000000,
    MONEY_COUNT_MAX_CENTS = 10000000,
    MONEY_PIECES_MAX = 9999,
    MONEY_DENOMINATIONS = 9,
    MONEY_ENTRY_FLAGS_ALL = 15,
    MONEY_VOID_FLAGS_ALL = 2,
    MONEY_COUNT_FLAGS_ALL = 15,
    MONEY_LEDGER_OFFSET_MAX = 6656
};

enum {
    MONEY_RECEIPT_BYTES = 40,
    MONEY_NIGHT_TOTALS_BYTES = 24,
    MONEY_MARK_BYTES = 8,
    MONEY_SALES_REJECTED_BYTES = 16,
    MONEY_FIGURES_BYTES = 8,
    MONEY_HOUR_BYTES = 8,
    MONEY_FORECAST_PUT_BYTES = 80,
    MONEY_FORECAST_SET_BYTES = 48,
    MONEY_FORECAST_NIGHT_BYTES = 8,
    MONEY_FORECAST_REJECTED_BYTES = 8,
    MONEY_LEDGER_ADD_BYTES = 56,
    MONEY_LEDGER_VOID_BYTES = 40,
    MONEY_LEDGER_COUNT_BYTES = 72,
    MONEY_ENTRY_ADDED_BYTES = 40,
    MONEY_ENTRY_VOIDED_BYTES = 16,
    MONEY_COUNT_RECORDED_BYTES = 64,
    MONEY_LEDGER_REJECTED_BYTES = 16,
    MONEY_ANSWERED_MONEY_BYTES = 72,
    MONEY_ANSWERED_BOOKS_BYTES = 56,
    MONEY_ANSWERED_WRITE_BYTES = 56,
    MONEY_IMPORTED_CALL_BYTES = 8
};

enum { MONEY_REG_DOOR = 1, MONEY_REG_BAR = 2, MONEY_REG_OTHER = 3 };
enum { MONEY_RECEIPT_OPEN = 1, MONEY_RECEIPT_COMPLETE = 2, MONEY_RECEIPT_VOID = 3 };
enum { MONEY_RECEIPT_SALE = 1, MONEY_RECEIPT_REFUND = 2 };
enum { MONEY_SOURCE_NONE = 0, MONEY_SOURCE_RECEIPTS = 1, MONEY_SOURCE_TOTALS = 2 };
enum { MONEY_SALES_COMMAND_RECEIPT = 1, MONEY_SALES_COMMAND_NIGHT_TOTALS = 2, MONEY_SALES_COMMAND_TAKEN_UP_TO = 3 };
enum { MONEY_SALES_REJECT_BAD_FIELD = 1, MONEY_SALES_REJECT_FULL = 7 };
enum { MONEY_FORECAST_IMPORT = 1, MONEY_FORECAST_HAND = 2 };
enum { MONEY_FORECAST_COMMAND_PUT = 1, MONEY_FORECAST_COMMAND_DROP = 2 };
enum { MONEY_FORECAST_REJECT_BAD_FIELD = 1, MONEY_FORECAST_REJECT_OLDER = 4, MONEY_FORECAST_REJECT_FULL = 5 };
enum { MONEY_LEDGER_IN = 1, MONEY_LEDGER_OUT = 2, MONEY_LEDGER_KINDS = 6, MONEY_LEDGER_CATEGORIES = 10 };
enum { MONEY_TILL_NONE = 0, MONEY_TILL_BOTH = 3 };

enum {
    MONEY_LEDGER_COMMAND_ADD_ENTRY = 1,
    MONEY_LEDGER_COMMAND_PUT_TEXT = 2,
    MONEY_LEDGER_COMMAND_VOID_ENTRY = 3,
    MONEY_LEDGER_COMMAND_RECORD_COUNT = 4,
    MONEY_LEDGER_COMMAND_PUT_IMPORTED_ENTRY = 5,
    MONEY_LEDGER_COMMAND_PUT_IMPORTED_COUNT = 6
};

enum { MONEY_LEDGER_REJECT_BAD_FIELD = 1, MONEY_LEDGER_REJECT_TEXT_DONE = 15, MONEY_LEDGER_TEXT_FIELDS = 4 };

enum {
    MONEY_OUTCOME_READ = 1,
    MONEY_OUTCOME_CHANGED = 2,
    MONEY_OUTCOME_UNCHANGED = 3,
    MONEY_OUTCOME_REFUSED = 4,
    MONEY_OUTCOME_BAD_ARGUMENTS = 5,
    MONEY_OUTCOME_BROKEN = 6
};

enum { MONEY_BOOKS_READ = 1, MONEY_BOOKS_BAD_ARGUMENTS = 2, MONEY_BOOKS_BROKEN = 3 };

enum {
    MONEY_WRITE_CHANGED = 1,
    MONEY_WRITE_REFUSED = 2,
    MONEY_WRITE_NOT_BOOKED = 3,
    MONEY_WRITE_BAD_ARGUMENTS = 4,
    MONEY_WRITE_BROKEN = 5
};

enum {
    MONEY_TILL_NO_RECEIPTS = 1,
    MONEY_TILL_ONLY_TOTALS = 2,
    MONEY_TILL_NO_CASH = 3,
    MONEY_TILL_ALREADY_BOOKED = 4,
    MONEY_TILL_TOO_MUCH = 5
};

typedef struct money_sales_receipt {
    uint32_t receipt;
    int32_t night;
    int64_t complete_utc;
    int32_t cash_cents;
    int32_t card_cents;
    int32_t other_cents;
    int32_t tip_cents;
    uint8_t reg;
    uint8_t status;
    uint8_t kind;
    uint8_t reserved[5];
} money_sales_receipt;

typedef struct money_sales_night_totals {
    int32_t night;
    uint32_t reserved;
    int64_t bar_cents;
    int64_t door_cents;
} money_sales_night_totals;

typedef struct money_sales_mark {
    int64_t up_to_utc;
} money_sales_mark;

typedef struct money_sales_rejected {
    uint32_t receipt;
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved[5];
} money_sales_rejected;

typedef struct money_sales_night_figures {
    int32_t night;
    uint8_t source;
    uint8_t final;
    uint16_t hours;
} money_sales_night_figures;

typedef struct money_sales_hour {
    uint16_t receipts;
    uint16_t reserved;
    int32_t cents;
} money_sales_hour;

typedef struct money_forecast_put {
    call_request call;
    int32_t night;
    uint8_t has;
    uint8_t reserved[3];
    int64_t low_cents;
    int64_t expected_cents;
    int64_t high_cents;
    int64_t bar_cents;
    int64_t door_cents;
} money_forecast_put;

typedef struct money_forecast_set {
    int32_t night;
    uint8_t has;
    uint8_t source;
    uint8_t reserved[2];
    int64_t low_cents;
    int64_t expected_cents;
    int64_t high_cents;
    int64_t bar_cents;
    int64_t door_cents;
} money_forecast_set;

typedef struct money_forecast_cleared {
    int32_t night;
    uint32_t reserved;
} money_forecast_cleared;

typedef struct money_forecast_rejected {
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} money_forecast_rejected;

typedef struct money_ledger_add {
    call_request call;
    int32_t night;
    int32_t amount_cents;
    uint32_t replaces;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint16_t counterparty_bytes;
    uint16_t note_bytes;
    uint8_t flags;
    uint8_t reserved[3];
} money_ledger_add;

typedef struct money_ledger_void {
    call_request call;
    uint32_t entry;
    uint8_t flags;
    uint8_t reason_bytes;
    uint8_t reserved[2];
} money_ledger_void;

typedef struct money_ledger_count {
    call_request call;
    int32_t night;
    int32_t counted_cents;
    int32_t coins_cents;
    uint16_t pieces[MONEY_DENOMINATIONS];
    uint16_t note_bytes;
    uint8_t flags;
    uint8_t reserved[7];
} money_ledger_count;

typedef struct money_ledger_entry_added {
    uint32_t entry;
    int32_t night;
    int32_t amount_cents;
    uint32_t recorded_by;
    uint32_t import_key;
    uint32_t replaces;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint16_t counterparty_bytes;
    uint16_t note_bytes;
    uint8_t flags;
    uint8_t text_missing;
    uint8_t reserved[6];
} money_ledger_entry_added;

typedef struct money_ledger_entry_voided {
    uint32_t entry;
    uint32_t voided_by;
    uint16_t number;
    uint8_t flags;
    uint8_t reason_bytes;
    uint32_t reserved;
} money_ledger_entry_voided;

typedef struct money_ledger_count_recorded {
    uint32_t count;
    int32_t night;
    int32_t counted_cents;
    uint32_t recorded_by;
    int64_t book_cents;
    uint32_t import_key;
    uint32_t correction_entry;
    int32_t coins_cents;
    uint16_t pieces[MONEY_DENOMINATIONS];
    uint16_t note_bytes;
    uint8_t flags;
    uint8_t text_missing;
    uint8_t reserved[6];
} money_ledger_count_recorded;

typedef struct money_ledger_rejected {
    uint32_t subject;
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t import_key;
} money_ledger_rejected;

typedef struct money_answered_money {
    call_request call;
    int64_t replaced_made_utc;
    int64_t replaced_expected_cents;
    int32_t night;
    int32_t first_night;
    int32_t last_night;
    uint16_t offset;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t replaced;
    uint8_t replaced_source;
    uint8_t reserved[4];
} money_answered_money;

typedef struct money_answered_cash_books {
    call_request call;
    int32_t first_night;
    int32_t last_night;
    int32_t night;
    uint32_t offset;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t kind;
    uint8_t category;
    uint8_t direction;
    uint8_t night_given;
    uint8_t reserved;
} money_answered_cash_books;

typedef struct money_answered_cash_write {
    call_request call;
    uint32_t subject;
    uint32_t replaces;
    int32_t night;
    int32_t counted_cents;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t flags;
    uint8_t reserved[3];
} money_answered_cash_write;

typedef struct money_imported_call {
    uint32_t person;
    uint16_t toolset;
    uint16_t tool;
} money_imported_call;

_Static_assert(sizeof(money_sales_receipt) == MONEY_RECEIPT_BYTES, "a receipt is 40 bytes");
_Static_assert(offsetof(money_sales_receipt, complete_utc) == 8, "money_sales_receipt.complete_utc is at 8");
_Static_assert(offsetof(money_sales_receipt, tip_cents) == 28, "money_sales_receipt.tip_cents is at 28");
_Static_assert(offsetof(money_sales_receipt, reserved) == 35, "money_sales_receipt.reserved is at 35");
_Static_assert(sizeof(money_sales_night_totals) == MONEY_NIGHT_TOTALS_BYTES, "night totals are 24 bytes");
_Static_assert(offsetof(money_sales_night_totals, door_cents) == 16, "money_sales_night_totals.door_cents is at 16");
_Static_assert(sizeof(money_sales_mark) == MONEY_MARK_BYTES, "a taken-up-to mark is 8 bytes");
_Static_assert(sizeof(money_sales_rejected) == MONEY_SALES_REJECTED_BYTES, "money.sales_rejected is 16 bytes");
_Static_assert(offsetof(money_sales_rejected, reason) == 10, "money_sales_rejected.reason is at 10");
_Static_assert(sizeof(money_sales_night_figures) == MONEY_FIGURES_BYTES, "the figures' fixed part is 8 bytes");
_Static_assert(offsetof(money_sales_night_figures, hours) == 6, "money_sales_night_figures.hours is at 6");
_Static_assert(sizeof(money_sales_hour) == MONEY_HOUR_BYTES, "an hour record is 8 bytes");
_Static_assert(offsetof(money_sales_hour, cents) == 4, "money_sales_hour.cents is at 4");
_Static_assert(sizeof(money_forecast_put) == MONEY_FORECAST_PUT_BYTES, "money.forecast_put is 80 bytes");
_Static_assert(offsetof(money_forecast_put, night) == 32, "money_forecast_put.night is at 32");
_Static_assert(offsetof(money_forecast_put, low_cents) == 40, "money_forecast_put.low_cents is at 40");
_Static_assert(offsetof(money_forecast_put, door_cents) == 72, "money_forecast_put.door_cents is at 72");
_Static_assert(sizeof(money_forecast_set) == MONEY_FORECAST_SET_BYTES, "money.forecast_set is 48 bytes");
_Static_assert(offsetof(money_forecast_set, low_cents) == 8, "money_forecast_set.low_cents is at 8");
_Static_assert(sizeof(money_forecast_cleared) == MONEY_FORECAST_NIGHT_BYTES, "money.forecast_cleared is 8 bytes");
_Static_assert(sizeof(money_forecast_rejected) == MONEY_FORECAST_REJECTED_BYTES, "money.forecast_rejected is 8 bytes");
_Static_assert(sizeof(money_ledger_add) == MONEY_LEDGER_ADD_BYTES, "money.ledger_add is 56 bytes");
_Static_assert(offsetof(money_ledger_add, counterparty_bytes) == 48, "money_ledger_add.counterparty_bytes is at 48");
_Static_assert(offsetof(money_ledger_add, flags) == 52, "money_ledger_add.flags is at 52");
_Static_assert(sizeof(money_ledger_void) == MONEY_LEDGER_VOID_BYTES, "money.ledger_void is 40 bytes");
_Static_assert(offsetof(money_ledger_void, reason_bytes) == 37, "money_ledger_void.reason_bytes is at 37");
_Static_assert(sizeof(money_ledger_count) == MONEY_LEDGER_COUNT_BYTES, "money.ledger_count is 72 bytes");
_Static_assert(offsetof(money_ledger_count, pieces) == 44, "money_ledger_count.pieces is at 44");
_Static_assert(offsetof(money_ledger_count, note_bytes) == 62, "money_ledger_count.note_bytes is at 62");
_Static_assert(offsetof(money_ledger_count, flags) == 64, "money_ledger_count.flags is at 64");
_Static_assert(sizeof(money_ledger_entry_added) == MONEY_ENTRY_ADDED_BYTES, "money.ledger_entry_added is 40 bytes");
_Static_assert(offsetof(money_ledger_entry_added, direction) == 24, "money_ledger_entry_added.direction is at 24");
_Static_assert(offsetof(money_ledger_entry_added, note_bytes) == 30, "money_ledger_entry_added.note_bytes is at 30");
_Static_assert(offsetof(money_ledger_entry_added, reserved) == 34, "money_ledger_entry_added.reserved is at 34");
_Static_assert(sizeof(money_ledger_entry_voided) == MONEY_ENTRY_VOIDED_BYTES, "money.ledger_entry_voided is 16 bytes");
_Static_assert(offsetof(money_ledger_entry_voided, reason_bytes) == 11, "money_ledger_entry_voided.reason_bytes at 11");
_Static_assert(sizeof(money_ledger_count_recorded) == MONEY_COUNT_RECORDED_BYTES, "money.ledger_count_recorded is 64");
_Static_assert(offsetof(money_ledger_count_recorded, book_cents) == 16, "money_ledger_count_recorded.book_cents at 16");
_Static_assert(offsetof(money_ledger_count_recorded, pieces) == 36, "money_ledger_count_recorded.pieces is at 36");
_Static_assert(offsetof(money_ledger_count_recorded, flags) == 56, "money_ledger_count_recorded.flags is at 56");
_Static_assert(sizeof(money_ledger_rejected) == MONEY_LEDGER_REJECTED_BYTES, "money.ledger_rejected is 16 bytes");
_Static_assert(offsetof(money_ledger_rejected, import_key) == 12, "money_ledger_rejected.import_key is at 12");
_Static_assert(sizeof(money_answered_money) == MONEY_ANSWERED_MONEY_BYTES, "money.answered_money is 72 bytes");
_Static_assert(offsetof(money_answered_money, night) == 48, "money_answered_money.night is at 48");
_Static_assert(offsetof(money_answered_money, offset) == 60, "money_answered_money.offset is at 60");
_Static_assert(offsetof(money_answered_money, reserved) == 68, "money_answered_money.reserved is at 68");
_Static_assert(sizeof(money_answered_cash_books) == MONEY_ANSWERED_BOOKS_BYTES, "money.answered_cash_books is 56");
_Static_assert(offsetof(money_answered_cash_books, text_bytes) == 48, "money_answered_cash_books.text_bytes at 48");
_Static_assert(sizeof(money_answered_cash_write) == MONEY_ANSWERED_WRITE_BYTES, "money.answered_cash_write is 56");
_Static_assert(offsetof(money_answered_cash_write, text_bytes) == 48, "money_answered_cash_write.text_bytes at 48");
_Static_assert(offsetof(money_answered_cash_write, flags) == 52, "money_answered_cash_write.flags is at 52");
_Static_assert(sizeof(money_imported_call) == MONEY_IMPORTED_CALL_BYTES, "money.imported_call is 8 bytes");

extern const ev_entry money_sales_put_receipt_entry;
extern const ev_entry money_sales_put_taken_up_to_entry;
extern const ev_entry money_sales_receipt_set_entry;
extern const ev_entry money_sales_night_totals_set_entry;
extern const ev_entry money_sales_night_totals_dropped_entry;
extern const ev_entry money_sales_taken_up_to_entry;
extern const ev_entry money_sales_rejected_entry;
extern const ev_entry money_sales_night_figures_entry;
extern const ev_entry money_forecast_put_entry;
extern const ev_entry money_forecast_set_entry;
extern const ev_entry money_forecast_cleared_entry;
extern const ev_entry money_forecast_rejected_entry;
extern const ev_entry money_ledger_add_entry;
extern const ev_entry money_ledger_void_entry;
extern const ev_entry money_ledger_count_entry;
extern const ev_entry money_ledger_entry_added_entry;
extern const ev_entry money_ledger_entry_voided_entry;
extern const ev_entry money_ledger_count_recorded_entry;
extern const ev_entry money_ledger_rejected_entry;
extern const ev_entry money_answered_money_entry;
extern const ev_entry money_answered_cash_books_entry;
extern const ev_entry money_answered_cash_write_entry;
extern const ev_entry money_imported_call_entry;
extern const ev_catalog money_catalog;
extern const declare_tool money_rows[];
extern const declare_table money_table;

#endif
