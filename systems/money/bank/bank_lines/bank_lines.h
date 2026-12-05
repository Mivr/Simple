#ifndef SYSTEMS_MONEY_BANK_BANK_LINES_BANK_LINES_H
#define SYSTEMS_MONEY_BANK_BANK_LINES_BANK_LINES_H

#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/money/bank/catalog/bank_catalog.h"

enum { BANK_LINES_SHAPE_HEAD = 1, BANK_LINES_SHAPE_LINE = 2, BANK_LINES_SHAPE_TEXT = 3 };

enum {
    BANK_LINES_KEY_TEXT = 1,
    BANK_LINES_KEY_DATE = 2,
    BANK_LINES_KEY_TIME = 3,
    BANK_LINES_KEY_WEEKDAY = 4,
    BANK_LINES_KEY_AMOUNT = 5,
    BANK_LINES_KEY_NUMBER = 6,
    BANK_LINES_KEY_ID = 7,
    BANK_LINES_KEY_NAME = 8,
    BANK_LINES_KEY_IBAN = 9,
    BANK_LINES_KEY_NOTE = 10,
    BANK_LINES_KEY_OFFSET = 11
};

enum {
    BANK_LINES_TEXT_BUDGET = 24000,
    BANK_LINES_NOT_SHOWN_RESERVE = 128,
    BANK_LINES_UTC_OFFSET_S = 7200,
    BANK_LINES_LAST_DAY = 84005,
    BANK_LINES_CURRENCY_EUR = 978
};

int32_t bank_lines_clamped_day(int64_t day);
int64_t bank_lines_clamped_moment(int64_t utc);
int64_t bank_lines_sum(int64_t first, int64_t second);
uint32_t bank_lines_limit(uint32_t start);
void bank_lines_put_date(rows *builder, int64_t day);
void bank_lines_put_time(rows *builder, int64_t utc);
void bank_lines_put_money(rows *builder, int64_t cents, uint16_t currency);
void bank_lines_put_eur(rows *builder, int64_t cents);
void bank_lines_put_account(rows *builder, const uint8_t account[BANK_ID_BYTES]);
void bank_lines_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset);

#endif
