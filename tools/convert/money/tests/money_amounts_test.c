#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "tools/convert/money/old/old_bank.h"
#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/old/old_pos.h"
#include "tools/convert/money/tests/money_kit.h"

enum { NIGHT = 20100, STAMP = 1736600000, CLERK = 3, PLAIN = 1234567 };

typedef void (*base_fn)(unsigned char *payload);

typedef struct amount_row {
    uint16_t old_type;
    uint16_t kind;
    uint8_t old_at;
    uint8_t new_at;
    uint8_t width;
    bool ranged;
    int64_t low;
    int64_t high;
    const char *name;
    base_fn base;
} amount_row;

static const char REASON[] = "Deposit.";
static const char IBAN[] = "GB82WEST12345698765432";

static void receipt_base(unsigned char *payload) {
    old_sales_receipt_t old = {9, NIGHT, STAMP, 0, 0, 0, 0, MONEY_REG_BAR, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, {0}};
    memcpy(payload, &old, sizeof old);
}

static void totals_base(unsigned char *payload) {
    old_sales_night_totals_t old = {NIGHT, 0, 0, 0};
    memcpy(payload, &old, sizeof old);
}

static void forecast_base(unsigned char *payload) {
    old_forecast_t old = {NIGHT, MONEY_FORECAST_HAS_ALL, MONEY_FORECAST_HAND, {0}, STAMP, 0, 0, 0, 0, 0};
    memcpy(payload, &old, sizeof old);
}

static void entry_base(unsigned char *payload) {
    old_ledger_entry_t old;
    memset(&old, 0, sizeof old);
    old.entry = 1;
    old.night = NIGHT;
    old.recorded_by = CLERK;
    old.recorded_utc = STAMP;
    old.direction = MONEY_LEDGER_OUT;
    old.kind = 2;
    old.category = 2;
    memcpy(payload, &old, sizeof old);
}

static void count_base(unsigned char *payload) {
    old_ledger_count_t old;
    memset(&old, 0, sizeof old);
    old.count = 1;
    old.night = NIGHT;
    old.recorded_by = CLERK;
    old.counted_utc = STAMP;
    memcpy(payload, &old, sizeof old);
}

static void item_base(unsigned char *payload) {
    old_pos_item_set_t old;
    memset(&old, 0, sizeof old);
    old.key = 4;
    old.pos_id = 5;
    memcpy(payload, &old, sizeof old);
}

static void change_base(unsigned char *payload) {
    old_pos_change_set_t old;
    memset(&old, 0, sizeof old);
    old.change = 1;
    old.key = 4;
    old.kind = 1;
    memcpy(payload, &old, sizeof old);
}

static void sale_base(unsigned char *payload) {
    old_cardpay_sale_t old;
    memset(&old, 0, sizeof old);
    old.sale_id[0] = 1;
    old.ins_utc = STAMP;
    old.night = NIGHT;
    old.status = 1;
    memcpy(payload, &old, sizeof old);
}

static void balance_base(unsigned char *payload) {
    old_wallet_balance_t old;
    memset(&old, 0, sizeof old);
    old.wallet = 2;
    old.changed_utc = STAMP;
    old.currency = 999;
    memcpy(payload, &old, sizeof old);
}

static void txn_base(unsigned char *payload) {
    old_wallet_txn_t old;
    memset(&old, 0, sizeof old);
    old.txn_id[0] = 1;
    old.created_utc = STAMP;
    old.wallet = 2;
    memcpy(payload, &old, sizeof old);
}

static void request_base(unsigned char *payload) {
    old_payreq_request_t old;
    memset(&old, 0, sizeof old);
    old.request = 1;
    old.requested_by = CLERK;
    old.requested_utc = STAMP;
    old.due_day = NIGHT;
    old.reason_len = sizeof REASON - 1u;
    old.iban_len = sizeof IBAN - 1u;
    memcpy(old.iban, IBAN, sizeof IBAN - 1u);
    memcpy(payload, &old, sizeof old);
}

static const amount_row ROWS[] = {
    {OLD_SALES_RECEIPT_SET, MONEY_SALES_RECEIPT_SET, 16, 16, 4, true, 0, 10000000, "cash_cents", receipt_base},
    {OLD_SALES_RECEIPT_SET, MONEY_SALES_RECEIPT_SET, 20, 20, 4, true, 0, 10000000, "card_cents", receipt_base},
    {OLD_SALES_RECEIPT_SET, MONEY_SALES_RECEIPT_SET, 24, 24, 4, true, 0, 10000000, "other_cents", receipt_base},
    {OLD_SALES_RECEIPT_SET, MONEY_SALES_RECEIPT_SET, 28, 28, 4, true, 0, 10000000, "tip_cents", receipt_base},
    {OLD_SALES_NIGHT_TOTALS_SET, MONEY_SALES_NIGHT_TOTALS_SET, 8, 8, 8, true, 0, 100000000, "bar_cents", totals_base},
    {OLD_SALES_NIGHT_TOTALS_SET, MONEY_SALES_NIGHT_TOTALS_SET, 16, 16, 8, true, 0, 100000000, "door_cents", totals_base},
    {OLD_FORECAST_SET, MONEY_FORECAST_SET, 16, 8, 8, true, 0, 100000000, "low_cents", forecast_base},
    {OLD_FORECAST_SET, MONEY_FORECAST_SET, 24, 16, 8, true, 0, 100000000, "expected_cents", forecast_base},
    {OLD_FORECAST_SET, MONEY_FORECAST_SET, 32, 24, 8, true, 0, 100000000, "high_cents", forecast_base},
    {OLD_FORECAST_SET, MONEY_FORECAST_SET, 40, 32, 8, true, 0, 100000000, "bar_cents", forecast_base},
    {OLD_FORECAST_SET, MONEY_FORECAST_SET, 48, 40, 8, true, 0, 100000000, "door_cents", forecast_base},
    {OLD_LEDGER_ENTRY_ADDED, MONEY_LEDGER_ENTRY_ADDED, 8, 8, 4, true, 0, 2000000, "amount_cents", entry_base},
    {OLD_LEDGER_COUNT_RECORDED, MONEY_LEDGER_COUNT_RECORDED, 8, 8, 4, true, 0, 10000000, "counted_cents", count_base},
    {OLD_LEDGER_COUNT_RECORDED, MONEY_LEDGER_COUNT_RECORDED, 24, 16, 8, false, INT64_MIN, INT64_MAX, "book_cents", count_base},
    {OLD_LEDGER_COUNT_RECORDED, MONEY_LEDGER_COUNT_RECORDED, 40, 32, 4, true, 0, 10000000, "coins_cents", count_base},
    {OLD_POS_ITEM_SET, POS_ITEM_SET, 8, 8, 4, false, INT32_MIN, INT32_MAX, "price_cents", item_base},
    {OLD_POS_CHANGE_SET, POS_CHANGE_SET, 12, 12, 4, false, INT32_MIN, INT32_MAX, "price_cents", change_base},
    {OLD_CARDPAY_SALE_SET, BANK_CARDPAY_SALE_SET, 28, 28, 4, true, -10000000, 10000000, "amount_cents", sale_base},
    {OLD_CARDPAY_SALE_SET, BANK_CARDPAY_SALE_SET, 32, 32, 4, true, 0, 10000000, "tip_cents", sale_base},
    {OLD_CARDPAY_SALE_SET, BANK_CARDPAY_SALE_SET, 36, 36, 4, true, 0, 10000000, "commission_cents", sale_base},
    {OLD_WALLET_BALANCE_SET, BANK_WALLET_BALANCE_SET, 8, 8, 8, true, -2000000000, 2000000000, "amount_cents", balance_base},
    {OLD_WALLET_BALANCE_SET, BANK_WALLET_BALANCE_SET, 16, 16, 8, true, -2000000000, 2000000000, "available_cents", balance_base},
    {OLD_WALLET_BALANCE_SET, BANK_WALLET_BALANCE_SET, 24, 24, 8, true, -2000000000, 2000000000, "overdraft_cents", balance_base},
    {OLD_WALLET_TXN_SET, BANK_WALLET_TXN_SET, 24, 24, 8, true, -2000000000, 2000000000, "amount_cents", txn_base},
    {OLD_WALLET_TXN_SET, BANK_WALLET_TXN_SET, 32, 32, 8, true, -2000000000, 2000000000, "balance_after_cents", txn_base},
    {OLD_PAYREQ_ADDED, BANK_PAYREQ_ADDED, 16, 8, 4, true, 1, 10000000, "amount_cents", request_base},
};

enum { ROW_COUNT = sizeof ROWS / sizeof ROWS[0] };

static void put(unsigned char *bytes, int64_t value, uint8_t width) {
    for (uint8_t index = 0; index < width; index++) bytes[index] = (unsigned char)((uint64_t)value >> (8u * index));
}

static uint64_t raw(int64_t value, uint8_t width) {
    return width == 8 ? (uint64_t)value : (uint64_t)value & 0xFFFFFFFFu;
}

static convert_rc convert_value(const amount_row *row, int64_t value, convert_report *report) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    kit_text text = {OLD_PAYREQ_REASON_SET, 0, 1, OLD_PAYREQ_FIELD_REASON, REASON, 255};
    row->base(payload);
    put(payload + row->old_at, value, row->width);
    if (!convert_money_kit_reset()) return CONVERT_ARG;
    convert_money_kit_log(row->old_type, 0, payload, CONVERT_OLD_PAYLOAD_BYTES);
    if (row->old_type == OLD_PAYREQ_ADDED) kit_log_text(&text);
    return convert_money_kit_convert(report);
}

static void exact(ctest_t *test, const amount_row *row, int64_t value) {
    convert_report report;
    unsigned char expected[8];
    int found;
    CHECK_EQ_I64(test, convert_value(row, value, &report), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    found = convert_money_kit_find(row->kind, 0);
    CHECK(test, found >= 0);
    if (found < 0) return;
    put(expected, value, row->width);
    CHECK_EQ_MEM(test, convert_money_kit_records[found].copy + row->new_at, row->width, expected, row->width);
}

static void refused(ctest_t *test, const amount_row *row, int64_t value) {
    convert_report report;
    CHECK_EQ_I64(test, convert_value(row, value, &report), CONVERT_RANGE);
    CHECK_EQ_U64(test, report.kind, row->kind);
    CHECK_EQ_STR(test, report.field, row->name);
    CHECK_EQ_U64(test, report.value, raw(value, row->width));
}

static void check_row(ctest_t *test, const amount_row *row) {
    exact(test, row, row->low);
    exact(test, row, row->high);
    exact(test, row, row->low < PLAIN && PLAIN < row->high ? PLAIN : row->high - 1);
    if (!row->ranged) return;
    refused(test, row, row->high + 1);
    if (row->low > INT32_MIN) refused(test, row, row->low - 1);
}

static void check_kinds(ctest_t *test, uint16_t first_old, uint16_t last_old) {
    uint32_t checked = 0;
    for (uint32_t index = 0; index < ROW_COUNT; index++) {
        if (ROWS[index].old_type < first_old || ROWS[index].old_type > last_old) continue;
        check_row(test, &ROWS[index]);
        checked++;
    }
    CHECK(test, checked > 0);
}

static void t_sales_and_forecast_amounts_are_exact(ctest_t *test) {
    check_kinds(test, OLD_SALES_RECEIPT_SET, OLD_FORECAST_SET);
}

static void t_ledger_amounts_are_exact(ctest_t *test) {
    check_kinds(test, OLD_LEDGER_ENTRY_ADDED, OLD_LEDGER_COUNT_RECORDED);
}

static void t_pos_prices_are_exact(ctest_t *test) {
    check_kinds(test, OLD_POS_ITEM_SET, OLD_POS_CHANGE_SET);
}

static void t_bank_amounts_are_exact(ctest_t *test) {
    check_kinds(test, OLD_CARDPAY_SALE_SET, OLD_PAYREQ_ADDED);
}

CTEST_SUITE("money_convert_amounts", {"sales_and_forecast_amounts_are_exact", t_sales_and_forecast_amounts_are_exact},
            {"ledger_amounts_are_exact", t_ledger_amounts_are_exact}, {"pos_prices_are_exact", t_pos_prices_are_exact},
            {"bank_amounts_are_exact", t_bank_amounts_are_exact})
