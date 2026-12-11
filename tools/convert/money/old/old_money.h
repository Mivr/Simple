#ifndef TOOLS_CONVERT_MONEY_OLD_OLD_MONEY_H
#define TOOLS_CONVERT_MONEY_OLD_OLD_MONEY_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_MONEY_VERSION = 1,
    OLD_LEDGER_COUNTERPARTY_BYTES = 32,
    OLD_LEDGER_REASON_BYTES = 52,
    OLD_LEDGER_DENOMINATIONS = 9,
    OLD_LEDGER_TEXT_ENTRY_NOTE = 1,
    OLD_LEDGER_TEXT_COUNT_NOTE = 2,
    OLD_LEDGER_KIND_CORRECTION = 5,
    OLD_LEDGER_FLAG_FROM_COUNT = 4
};

enum {
    OLD_SALES_PUT_RECEIPT = 0x0500,
    OLD_SALES_PUT_TAKEN_UP_TO = 0x0502,
    OLD_SALES_RECEIPT_SET = 0x0540,
    OLD_SALES_NIGHT_TOTALS_SET = 0x0541,
    OLD_SALES_NIGHT_TOTALS_DROPPED = 0x0542,
    OLD_SALES_TAKEN_UP_TO = 0x0543,
    OLD_SALES_REJECTED = 0x0544
};

enum {
    OLD_FORECAST_PUT = 0x0510,
    OLD_FORECAST_DROP = 0x0511,
    OLD_FORECAST_SET = 0x0550,
    OLD_FORECAST_CLEARED = 0x0551,
    OLD_FORECAST_REJECTED = 0x0552
};

enum {
    OLD_LEDGER_ADD_ENTRY = 0x0520,
    OLD_LEDGER_PUT_IMPORTED_COUNT = 0x0525,
    OLD_LEDGER_ENTRY_ADDED = 0x0560,
    OLD_LEDGER_TEXT_SET = 0x0561,
    OLD_LEDGER_ENTRY_VOIDED = 0x0562,
    OLD_LEDGER_COUNT_RECORDED = 0x0563,
    OLD_LEDGER_REJECTED = 0x0564
};

typedef struct old_sales_receipt_t {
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
} old_sales_receipt_t;

typedef struct old_sales_night_totals_t {
    int32_t night;
    uint32_t reserved;
    int64_t bar_cents;
    int64_t door_cents;
} old_sales_night_totals_t;

typedef struct old_sales_taken_up_to_t {
    int64_t up_to_utc;
} old_sales_taken_up_to_t;

typedef struct old_sales_rejected_t {
    uint32_t receipt;
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved[5];
} old_sales_rejected_t;

typedef struct old_forecast_t {
    int32_t night;
    uint8_t has;
    uint8_t source;
    uint8_t reserved[2];
    int64_t made_utc;
    int64_t low_cents;
    int64_t expected_cents;
    int64_t high_cents;
    int64_t bar_cents;
    int64_t door_cents;
} old_forecast_t;

typedef struct old_forecast_night_id_t {
    int32_t night;
    uint32_t reserved;
} old_forecast_night_id_t;

typedef struct old_forecast_rejected_t {
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} old_forecast_rejected_t;

typedef struct old_ledger_entry_t {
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
    char counterparty[OLD_LEDGER_COUNTERPARTY_BYTES];
} old_ledger_entry_t;

typedef struct old_ledger_void_t {
    uint32_t entry;
    uint32_t voided_by;
    int64_t voided_utc;
    uint16_t number;
    uint8_t flags;
    uint8_t reason_len;
    char reason[OLD_LEDGER_REASON_BYTES];
} old_ledger_void_t;

typedef struct old_ledger_count_t {
    uint32_t count;
    int32_t night;
    int32_t counted_cents;
    uint32_t recorded_by;
    int64_t counted_utc;
    int64_t book_cents;
    uint32_t import_key;
    uint32_t correction_entry;
    int32_t coins_cents;
    uint16_t pieces[OLD_LEDGER_DENOMINATIONS];
    uint8_t flags;
    uint8_t reserved;
    uint16_t note_len;
    uint8_t reserved2[6];
} old_ledger_count_t;

typedef struct old_ledger_rejected_t {
    uint32_t subject;
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t import_key;
} old_ledger_rejected_t;

_Static_assert(sizeof(old_sales_receipt_t) == 40, "the old receipt is 40 bytes");
_Static_assert(offsetof(old_sales_receipt_t, complete_utc) == 8, "old_sales_receipt_t.complete_utc is at 8");
_Static_assert(offsetof(old_sales_receipt_t, reserved) == 35, "old_sales_receipt_t.reserved is at 35");
_Static_assert(sizeof(old_sales_night_totals_t) == 24, "the old night totals are 24 bytes");
_Static_assert(offsetof(old_sales_night_totals_t, door_cents) == 16, "old_sales_night_totals_t.door_cents is at 16");
_Static_assert(sizeof(old_sales_taken_up_to_t) == 8, "the old mark is 8 bytes");
_Static_assert(sizeof(old_sales_rejected_t) == 16, "the old sales rejection is 16 bytes");
_Static_assert(offsetof(old_sales_rejected_t, command) == 8, "old_sales_rejected_t.command is at 8");
_Static_assert(sizeof(old_forecast_t) == 56, "the old forecast is 56 bytes");
_Static_assert(offsetof(old_forecast_t, made_utc) == 8, "old_forecast_t.made_utc is at 8");
_Static_assert(offsetof(old_forecast_t, low_cents) == 16, "old_forecast_t.low_cents is at 16");
_Static_assert(offsetof(old_forecast_t, door_cents) == 48, "old_forecast_t.door_cents is at 48");
_Static_assert(sizeof(old_forecast_night_id_t) == 8, "the old forecast night is 8 bytes");
_Static_assert(sizeof(old_forecast_rejected_t) == 8, "the old forecast rejection is 8 bytes");
_Static_assert(offsetof(old_forecast_rejected_t, command) == 4, "old_forecast_rejected_t.command is at 4");
_Static_assert(sizeof(old_ledger_entry_t) == 72, "the old entry is 72 bytes");
_Static_assert(offsetof(old_ledger_entry_t, recorded_utc) == 16, "old_ledger_entry_t.recorded_utc is at 16");
_Static_assert(offsetof(old_ledger_entry_t, direction) == 32, "old_ledger_entry_t.direction is at 32");
_Static_assert(offsetof(old_ledger_entry_t, note_len) == 38, "old_ledger_entry_t.note_len is at 38");
_Static_assert(offsetof(old_ledger_entry_t, counterparty) == 40, "old_ledger_entry_t.counterparty is at 40");
_Static_assert(sizeof(old_ledger_void_t) == 72, "the old void is 72 bytes");
_Static_assert(offsetof(old_ledger_void_t, number) == 16, "old_ledger_void_t.number is at 16");
_Static_assert(offsetof(old_ledger_void_t, reason) == 20, "old_ledger_void_t.reason is at 20");
_Static_assert(sizeof(old_ledger_count_t) == 72, "the old count is 72 bytes");
_Static_assert(offsetof(old_ledger_count_t, book_cents) == 24, "old_ledger_count_t.book_cents is at 24");
_Static_assert(offsetof(old_ledger_count_t, pieces) == 44, "old_ledger_count_t.pieces is at 44");
_Static_assert(offsetof(old_ledger_count_t, flags) == 62, "old_ledger_count_t.flags is at 62");
_Static_assert(offsetof(old_ledger_count_t, note_len) == 64, "old_ledger_count_t.note_len is at 64");
_Static_assert(offsetof(old_ledger_count_t, reserved2) == 66, "old_ledger_count_t.reserved2 is at 66");
_Static_assert(sizeof(old_ledger_rejected_t) == 16, "the old ledger rejection is 16 bytes");
_Static_assert(offsetof(old_ledger_rejected_t, command) == 8, "old_ledger_rejected_t.command is at 8");
_Static_assert(offsetof(old_ledger_rejected_t, import_key) == 12, "old_ledger_rejected_t.import_key is at 12");

#endif
