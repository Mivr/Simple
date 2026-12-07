#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/old/old_pos.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    NUMBER_BYTES = 4,
    BYTE_BITS = 8,
    UTC_OFFSET = 7200,
    STATUS_OPEN = 1,
    STATUS_COMPLETE = 2,
    KIND_SALE = 1,
    REGISTER_DOOR = 1,
    REGISTER_BAR = 2,
    REJECT_TOO_OLD = 5,
    FORECAST_LOW_HIGH = 3,
    SOURCE_HAND = 2,
    LEDGER_IN = 1,
    LEDGER_OUT = 2,
    KIND_INCOME = 1,
    KIND_EXPENSE = 2,
    CATEGORY_OPERATIONS = 1,
    CATEGORY_SUPPLIES = 2,
    TILL_DOOR = 1,
    COUNT_HAS_PIECES = 1,
    REJECT_BAD_AMOUNT = 3,
    RECORDER = 3,
    VOIDER = 4
};

void fixture_number_id(uint8_t identifier[FIXTURE_ID_BYTES], uint32_t number) {
    memset(identifier, 0, FIXTURE_ID_BYTES);
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) identifier[index] = (uint8_t)(number >> (BYTE_BITS * index));
}

static bool cutting;

void fixture_cut_money_texts(bool cut) {
    cutting = cut;
}

void fixture_parts(uint16_t type, uint32_t owner, uint8_t field, const char *words) {
    textparts_part_t part;
    core_str_t text = {words, strlen(words)};
    size_t count = textparts_count(text);
    if (cutting && count > 1) count--;
    for (size_t index = 0; index < count; index++) {
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        fixture_number_id(part.owner, owner);
        part.field = field;
        fixture_fact(type, &part, sizeof part);
    }
}

static int64_t night_time(int32_t night, int64_t seconds) {
    return eutime_night_start_utc(night, UTC_OFFSET) + seconds;
}

static void receipt(uint32_t number, uint8_t lane, int32_t cash, int32_t card) {
    old_sales_receipt_t payload;
    memset(&payload, 0, sizeof payload);
    payload.receipt = number;
    payload.night = FIXTURE_FIRST_DAY;
    payload.complete_utc = night_time(FIXTURE_FIRST_DAY, UTC_OFFSET + (int64_t)number);
    payload.cash_cents = cash;
    payload.card_cents = card;
    payload.tip_cents = card / 10;
    payload.reg = lane;
    payload.status = cash + card == 0 ? STATUS_OPEN : STATUS_COMPLETE;
    payload.kind = KIND_SALE;
    fixture_fact(OLD_SALES_RECEIPT_SET, &payload, sizeof payload);
}

static void night_totals(int32_t night, int64_t bar, int64_t door) {
    old_sales_night_totals_t payload;
    memset(&payload, 0, sizeof payload);
    payload.night = night;
    payload.bar_cents = bar;
    payload.door_cents = door;
    fixture_fact(OLD_SALES_NIGHT_TOTALS_SET, &payload, sizeof payload);
}

static void sales_rejected(uint32_t number, int32_t night) {
    old_sales_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.receipt = number;
    payload.night = night;
    payload.command = OLD_SALES_PUT_RECEIPT;
    payload.reason = REJECT_TOO_OLD;
    fixture_fact(OLD_SALES_REJECTED, &payload, sizeof payload);
}

static void forecast(int32_t night, int64_t low, int64_t expected, int64_t high) {
    old_forecast_t payload;
    memset(&payload, 0, sizeof payload);
    payload.night = night;
    payload.has = FORECAST_LOW_HIGH;
    payload.source = SOURCE_HAND;
    payload.made_utc = FIXTURE_FIRST_TIME;
    payload.low_cents = low;
    payload.expected_cents = expected;
    payload.high_cents = high;
    fixture_fact(OLD_FORECAST_SET, &payload, sizeof payload);
}

void fixture_sales(void) {
    old_sales_taken_up_to_t taken = {FIXTURE_FIRST_TIME + 100000};
    receipt(1, REGISTER_DOOR, 5000, 3000);
    receipt(2, REGISTER_BAR, 700, 0);
    receipt(3, REGISTER_BAR, 0, 0);
    night_totals(FIXTURE_FIRST_DAY + 1, 4000, 2000);
    fixture_fact(OLD_SALES_TAKEN_UP_TO, &taken, sizeof taken);
    sales_rejected(9, FIXTURE_FIRST_DAY);
    forecast(FIXTURE_FIRST_DAY + 2, 1000, 3000, 5000);
}

static void entry_payload(old_ledger_entry_t *payload, uint32_t number, int32_t night, int32_t cents) {
    memset(payload, 0, sizeof *payload);
    payload->entry = number;
    payload->night = night;
    payload->amount_cents = cents;
    payload->recorded_by = RECORDER;
    payload->recorded_utc = night_time(night, 9000);
}

static void cash_entry(uint32_t number, int32_t cents, const char *counterparty, const char *note) {
    old_ledger_entry_t payload;
    entry_payload(&payload, number, FIXTURE_FIRST_DAY, cents);
    payload.direction = LEDGER_OUT;
    payload.kind = KIND_EXPENSE;
    payload.category = CATEGORY_SUPPLIES;
    payload.note_len = (uint16_t)strlen(note);
    memcpy(payload.counterparty, counterparty, strlen(counterparty));
    fixture_fact(OLD_LEDGER_ENTRY_ADDED, &payload, sizeof payload);
    fixture_parts(OLD_LEDGER_TEXT_SET, number, OLD_LEDGER_TEXT_ENTRY_NOTE, note);
}

static void cash_income(uint32_t number, int32_t night, int32_t cents) {
    old_ledger_entry_t payload;
    entry_payload(&payload, number, night, cents);
    payload.direction = LEDGER_IN;
    payload.kind = KIND_INCOME;
    payload.category = CATEGORY_OPERATIONS;
    payload.till = TILL_DOOR;
    fixture_fact(OLD_LEDGER_ENTRY_ADDED, &payload, sizeof payload);
}

static void cash_void(uint32_t entry, uint16_t number, const char *reason) {
    old_ledger_void_t payload;
    memset(&payload, 0, sizeof payload);
    payload.entry = entry;
    payload.voided_by = VOIDER;
    payload.voided_utc = FIXTURE_FIRST_TIME + 90000;
    payload.number = number;
    payload.reason_len = (uint8_t)strlen(reason);
    memcpy(payload.reason, reason, strlen(reason));
    fixture_fact(OLD_LEDGER_ENTRY_VOIDED, &payload, sizeof payload);
}

static void cash_count(uint32_t number, int32_t night, int32_t counted, const char *note) {
    old_ledger_count_t payload;
    memset(&payload, 0, sizeof payload);
    payload.count = number;
    payload.night = night;
    payload.counted_cents = counted;
    payload.recorded_by = RECORDER;
    payload.counted_utc = night_time(night, 10000);
    payload.book_cents = counted - 150;
    payload.coins_cents = 250;
    payload.pieces[0] = 4;
    payload.pieces[OLD_LEDGER_DENOMINATIONS - 1] = 2;
    payload.flags = COUNT_HAS_PIECES;
    payload.note_len = (uint16_t)strlen(note);
    fixture_fact(OLD_LEDGER_COUNT_RECORDED, &payload, sizeof payload);
    fixture_parts(OLD_LEDGER_TEXT_SET, number, OLD_LEDGER_TEXT_COUNT_NOTE, note);
}

void fixture_ledger(void) {
    old_ledger_rejected_t rejected;
    cash_entry(1, 1250, "Supplier One", "Bought ice for the bar and the kitchen, two bags each, paid in cash at the door");
    cash_income(2, FIXTURE_FIRST_DAY, 400);
    cash_void(1, 1, "typed twice");
    fixture_cut_money_texts(true);
    cash_entry(3, 990, "Supplier Two", "Paper cups and straws for the summer terrace, the last part of this note never arrives");
    fixture_cut_money_texts(false);
    cash_count(1, FIXTURE_FIRST_DAY, 6000, "end of night");
    memset(&rejected, 0, sizeof rejected);
    rejected.subject = 9;
    rejected.night = FIXTURE_FIRST_DAY;
    rejected.command = OLD_LEDGER_ADD_ENTRY;
    rejected.reason = REJECT_BAD_AMOUNT;
    fixture_fact(OLD_LEDGER_REJECTED, &rejected, sizeof rejected);
}
