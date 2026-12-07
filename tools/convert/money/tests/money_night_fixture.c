#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/tests/money_night_fixture.h"

enum { HOUR = 3600, DOOR = 1, BAR = 2, COMPLETE = 2, SALE = 1, REFUND = 2, RECEIPTS = 1, TOTALS = 2 };

typedef struct fixture_receipt {
    uint32_t receipt;
    uint8_t reg;
    uint8_t kind;
    int32_t after_start;
    int32_t cash_cents;
    int32_t card_cents;
    int32_t other_cents;
    int32_t tip_cents;
} fixture_receipt;

static const fixture_receipt RECEIPT_ROWS[] = {
    {101, DOOR, SALE, HOUR / 2, 1000, 0, 0, 0},
    {102, BAR, SALE, 3 * HOUR + 600, 1250, 3075, 10, 200},
    {103, BAR, SALE, 3 * HOUR + 3000, 0, 999, 0, 0},
    {104, BAR, REFUND, 5 * HOUR + 60, 500, 0, 0, 0},
    {105, BAR, SALE, 23 * HOUR + 1800, 0, 700, 0, 0},
};

static const fixture_night NIGHTS[FIXTURE_NIGHTS] = {
    {FIXTURE_NIGHT, RECEIPTS, 1, 6, 0, {{0, 0, 1, 1000}, {1, 3, 2, 5134}, {1, 5, 0, -500}, {1, 23, 1, 700}}},
    {FIXTURE_TOTALS_NIGHT, TOTALS, 1, 2, 0, {{0, 0, 0, 0}}},
    {FIXTURE_DROPPED_NIGHT, 0, 0, 7, 0, {{0, 0, 0, 0}}},
};

static uint32_t receipt_record(uint32_t row, unsigned char *payload) {
    const fixture_receipt *source = &RECEIPT_ROWS[row];
    old_sales_receipt_t old;
    memset(&old, 0, sizeof old);
    old.receipt = source->receipt;
    old.night = FIXTURE_NIGHT;
    old.complete_utc = (int64_t)FIXTURE_NIGHT_START_UTC + source->after_start;
    old.cash_cents = source->cash_cents;
    old.card_cents = source->card_cents;
    old.other_cents = source->other_cents;
    old.tip_cents = source->tip_cents;
    old.reg = source->reg;
    old.status = COMPLETE;
    old.kind = source->kind;
    memcpy(payload, &old, sizeof old);
    return sizeof old;
}

static uint32_t totals_record(int32_t night, int64_t bar, int64_t door, unsigned char *payload) {
    old_sales_night_totals_t old = {night, 0, bar, door};
    memcpy(payload, &old, sizeof old);
    return sizeof old;
}

static uint32_t mark_record(unsigned char *payload) {
    old_sales_taken_up_to_t old = {(int64_t)FIXTURE_NIGHT_START_UTC + FIXTURE_DAY_SECONDS + 60};
    memcpy(payload, &old, sizeof old);
    return sizeof old;
}

uint32_t fixture_record(uint32_t index, uint16_t *type, unsigned char *payload) {
    static const uint8_t RECEIPT_AT[FIXTURE_RECORDS] = {0, 1, 0xFF, 2, 3, 0xFF, 4, 0xFF, 0xFF};
    memset(payload, 0, FIXTURE_PAYLOAD_BYTES);
    *type = OLD_SALES_RECEIPT_SET;
    if (index < FIXTURE_RECORDS && RECEIPT_AT[index] != 0xFF) return receipt_record(RECEIPT_AT[index], payload);
    *type = OLD_SALES_NIGHT_TOTALS_SET;
    if (index == 2) return totals_record(FIXTURE_TOTALS_NIGHT, 812345, 56789, payload);
    if (index == 5) return totals_record(FIXTURE_DROPPED_NIGHT, 4000, 600, payload);
    *type = OLD_SALES_NIGHT_TOTALS_DROPPED;
    if (index == 7) return totals_record(FIXTURE_DROPPED_NIGHT, 0, 0, payload);
    *type = OLD_SALES_TAKEN_UP_TO;
    return mark_record(payload);
}

const fixture_night *fixture_expected(uint32_t index) {
    return index < FIXTURE_NIGHTS ? &NIGHTS[index] : NULL;
}

int32_t fixture_cell_cents(const fixture_night *night, uint32_t lane, uint32_t hour, uint16_t *receipts) {
    *receipts = 0;
    for (uint32_t index = 0; index < FIXTURE_CELLS; index++) {
        const fixture_cell *cell = &night->cells[index];
        if (cell->lane != lane || cell->hour != hour || (cell->receipts == 0 && cell->cents == 0)) continue;
        *receipts = cell->receipts;
        return cell->cents;
    }
    return 0;
}
