#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthend/monthend.h"
#include "systems/club/books/recon/recon.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/money/forecast/forecast.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/pos/catalog/catalog.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/bank/wallet/wallet.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { BASE_MONEY = 5, BASE_POS = 7, BASE_BANK = 0x0C, BASE_INVOICES = 0x0E, BASE_BOOKS = 0x10 };

static const ev_type_t *find_row(const ev_type_t *rows, size_t count, uint16_t type) {
    for (size_t index = 0; index < count; index++) {
        if (rows[index].id == type) return &rows[index];
    }
    return NULL;
}

static const ev_type_t *money_row(uint16_t type) {
    const ev_type_t *row = find_row(sales_types, sales_n_types, type);
    if (row == NULL) row = find_row(forecast_types, forecast_n_types, type);
    if (row == NULL) row = find_row(ledger_types, ledger_n_types, type);
    return row;
}

static const ev_type_t *bank_row(uint16_t type) {
    const ev_type_t *row = find_row(cardpay_types, cardpay_n_types, type);
    if (row == NULL) row = find_row(wallet_types, wallet_n_types, type);
    if (row == NULL) row = find_row(payreq_types, payreq_n_types, type);
    return row;
}

static const ev_type_t *books_row(uint16_t type) {
    const ev_type_t *row = find_row(bankbook_types, bankbook_n_types, type);
    if (row == NULL) row = find_row(recon_types, recon_n_types, type);
    if (row == NULL) row = find_row(fiscal_types, fiscal_n_types, type);
    if (row == NULL) row = find_row(monthend_types, monthend_n_types, type);
    return row;
}

bool fx_money_type(uint16_t type) {
    unsigned base = type >> 8;
    return base == BASE_MONEY || base == BASE_POS || base == BASE_BANK || base == BASE_INVOICES || base == BASE_BOOKS;
}

const ev_type_t *fx_money_row(uint16_t type) {
    switch (type >> 8) {
    case BASE_MONEY: return money_row(type);
    case BASE_POS: return pos_type(type);
    case BASE_BANK: return bank_row(type);
    case BASE_INVOICES: return find_row(invoices_types, invoices_n_types, type);
    default: return books_row(type);
    }
}

static int64_t night_time(int32_t night, int64_t seconds) {
    return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + seconds;
}

static void put_receipt(const sales_receipt_t *payload) {
    fx_fact(SALES_RECEIPT_SET, payload, sizeof *payload);
}

void fx_receipt(uint32_t receipt, uint8_t reg, int32_t cash, int32_t card) {
    sales_receipt_t payload;
    memset(&payload, 0, sizeof payload);
    payload.receipt = receipt;
    payload.night = FX_FIRST_DAY;
    payload.complete_utc = night_time(FX_FIRST_DAY, 7200 + (int64_t)receipt);
    payload.cash_cents = cash;
    payload.card_cents = card;
    payload.tip_cents = card / 10;
    payload.reg = reg;
    payload.status = SALES_STATUS_COMPLETE;
    payload.kind = SALES_KIND_SALE;
    put_receipt(&payload);
}

void fx_open_receipt(uint32_t receipt, uint8_t reg) {
    sales_receipt_t payload;
    memset(&payload, 0, sizeof payload);
    payload.receipt = receipt;
    payload.night = FX_FIRST_DAY;
    payload.reg = reg;
    payload.status = SALES_STATUS_OPEN;
    payload.kind = SALES_KIND_SALE;
    put_receipt(&payload);
}

void fx_night_totals(int32_t night, int64_t bar, int64_t door) {
    sales_night_totals_t payload;
    memset(&payload, 0, sizeof payload);
    payload.night = night;
    payload.bar_cents = bar;
    payload.door_cents = door;
    fx_fact(SALES_NIGHT_TOTALS_SET, &payload, sizeof payload);
}

void fx_taken_up_to(int64_t utc) {
    sales_taken_up_to_t payload = {utc};
    fx_fact(SALES_TAKEN_UP_TO, &payload, sizeof payload);
}

void fx_sales_rejected(uint32_t receipt, int32_t night) {
    sales_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.receipt = receipt;
    payload.night = night;
    payload.command = SALES_PUT_RECEIPT;
    payload.reason = SALES_REJECT_TOO_OLD;
    fx_fact(SALES_REJECTED, &payload, sizeof payload);
}

void fx_forecast(int32_t night, int64_t low, int64_t expected, int64_t high) {
    forecast_t payload;
    memset(&payload, 0, sizeof payload);
    payload.night = night;
    payload.has = FORECAST_HAS_LOW | FORECAST_HAS_HIGH;
    payload.source = FORECAST_SOURCE_HAND;
    payload.made_utc = FX_FIRST_NIGHT;
    payload.low_cents = low;
    payload.expected_cents = expected;
    payload.high_cents = high;
    fx_fact(FORECAST_SET, &payload, sizeof payload);
}

static void ledger_note_parts(uint32_t number, uint8_t field, const char *note) {
    textparts_part_t part;
    core_str_t text = {note, strlen(note)};
    for (size_t index = 0; index < textparts_count(text); index++) {
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        club_id_from_u32(part.owner, number);
        part.field = field;
        fx_fact(LEDGER_TEXT_SET, &part, sizeof part);
    }
}

void fx_cash_entry(uint32_t number, int32_t cents, const char *counterparty, const char *note) {
    ledger_entry_t payload;
    memset(&payload, 0, sizeof payload);
    payload.entry = number;
    payload.night = FX_FIRST_DAY;
    payload.amount_cents = cents;
    payload.recorded_by = 3;
    payload.recorded_utc = night_time(FX_FIRST_DAY, 9000);
    payload.direction = LEDGER_OUT;
    payload.kind = LEDGER_KIND_EXPENSE;
    payload.category = LEDGER_CATEGORY_SUPPLIES;
    payload.till = LEDGER_TILL_NONE;
    payload.note_len = (uint16_t)strlen(note);
    memcpy(payload.counterparty, counterparty, strlen(counterparty));
    fx_fact(LEDGER_ENTRY_ADDED, &payload, sizeof payload);
    ledger_note_parts(number, LEDGER_TEXT_ENTRY_NOTE, note);
}

void fx_cash_income(uint32_t number, int32_t night, int32_t cents) {
    ledger_entry_t payload;
    memset(&payload, 0, sizeof payload);
    payload.entry = number;
    payload.night = night;
    payload.amount_cents = cents;
    payload.recorded_by = 3;
    payload.recorded_utc = night_time(night, 9100);
    payload.direction = LEDGER_IN;
    payload.kind = LEDGER_KIND_INCOME;
    payload.category = LEDGER_CATEGORY_OPERATIONS;
    payload.till = LEDGER_TILL_DOOR;
    fx_fact(LEDGER_ENTRY_ADDED, &payload, sizeof payload);
}

void fx_cash_void(uint32_t entry, uint16_t number, const char *reason) {
    ledger_void_t payload;
    memset(&payload, 0, sizeof payload);
    payload.entry = entry;
    payload.voided_by = 4;
    payload.voided_utc = FX_FIRST_NIGHT + 90000;
    payload.number = number;
    payload.reason_len = (uint8_t)strlen(reason);
    memcpy(payload.reason, reason, strlen(reason));
    fx_fact(LEDGER_ENTRY_VOIDED, &payload, sizeof payload);
}

void fx_cash_count(uint32_t number, int32_t night, int32_t counted, const char *note) {
    ledger_count_t payload;
    memset(&payload, 0, sizeof payload);
    payload.count = number;
    payload.night = night;
    payload.counted_cents = counted;
    payload.recorded_by = 3;
    payload.counted_utc = night_time(night, 10000);
    payload.book_cents = counted - 150;
    payload.coins_cents = 250;
    payload.pieces[0] = 4;
    payload.pieces[8] = 2;
    payload.flags = LEDGER_COUNT_HAS_PIECES;
    payload.note_len = (uint16_t)strlen(note);
    fx_fact(LEDGER_COUNT_RECORDED, &payload, sizeof payload);
    ledger_note_parts(number, LEDGER_TEXT_COUNT_NOTE, note);
}

void fx_cash_rejected(int32_t night) {
    ledger_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.id = 9;
    payload.night = night;
    payload.command = LEDGER_ADD_ENTRY;
    payload.reason = LEDGER_REJECT_BAD_AMOUNT;
    fx_fact(LEDGER_REJECTED, &payload, sizeof payload);
}
