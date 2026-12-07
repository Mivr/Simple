#ifndef LIB_VIEW_WORDS_WORDS_H
#define LIB_VIEW_WORDS_WORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"

enum {
    WORDS_DATE_BYTES = 10,
    WORDS_MONTH_BYTES = 7,
    WORDS_CLOCK_BYTES = 5,
    WORDS_TIME_BYTES = 16,
    WORDS_CENTS_BYTES = 24,
    WORDS_UUID_BYTES = 36,
    WORDS_IDENTITY_BYTES = 16,
    WORDS_FIRST_DAY = 0,
    WORDS_LAST_DAY = 84005,
    WORDS_BASE_LIMIT_S = 64800
};

typedef struct words_noun {
    const char *one;
    const char *many;
} words_noun;

size_t words_date_text(int64_t day, char *place, size_t capacity);
size_t words_month_text(int64_t day, char *place, size_t capacity);
size_t words_time_text(int64_t utc, int32_t base_offset_s, char *place, size_t capacity);
size_t words_clock_text(int64_t utc, int32_t base_offset_s, char *place, size_t capacity);
size_t words_cents_text(int64_t cents, char *place, size_t capacity);
size_t words_uuid_text(const uint8_t identity[WORDS_IDENTITY_BYTES], char *place, size_t capacity);
core_str_t words_currency_code(uint16_t currency);

void words_put_date(rows *builder, uint8_t key, int64_t day);
void words_put_month(rows *builder, uint8_t key, int64_t day);
void words_put_time(rows *builder, uint8_t key, int64_t utc, int32_t base_offset_s);
void words_put_clock(rows *builder, uint8_t key, int64_t utc, int32_t base_offset_s);
void words_put_hours_minutes(rows *builder, uint8_t key, int64_t minutes);
void words_put_uuid(rows *builder, uint8_t key, const uint8_t identity[WORDS_IDENTITY_BYTES]);
void words_put_count(rows *builder, uint8_t key, uint64_t count, const words_noun *noun);
void words_put_euro(rows *builder, uint8_t key, int64_t cents);
void words_put_signed(rows *builder, uint8_t key, int64_t cents);
void words_put_code(rows *builder, uint8_t key, uint16_t currency);
void words_put_sum(rows *builder, uint8_t key, int64_t cents, uint16_t currency);
void words_put_money(rows *builder, uint8_t key, int64_t cents, uint16_t currency);
void words_put_money_blank_code(rows *builder, uint8_t key, int64_t cents, uint16_t currency);

#endif
