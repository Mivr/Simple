#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"

enum { INPUT_BYTES = 28, BYTE_BITS = 8, SECONDS_DAY = 86400, MODEL_BYTES = 64, TEXT_BYTES = 256, BASE_LIMIT = 64800 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct model_civil {
    int64_t year;
    int64_t month;
    int64_t day;
} model_civil;

static void require(int holds) {
    if (!holds) abort();
}

static uint64_t bits_of(const uint8_t *data, size_t count) {
    uint64_t bits = 0;
    for (size_t index = 0; index < count; index++) bits |= (uint64_t)data[index] << (BYTE_BITS * index);
    return bits;
}

static int64_t model_held(int64_t value, int64_t first, int64_t last) {
    return value < first ? first : (value > last ? last : value);
}

static model_civil model_civil_of(int64_t days) {
    int64_t shifted = days + 719468;
    int64_t era = shifted / 146097;
    int64_t of_era = shifted - era * 146097;
    int64_t year_of_era = (of_era - of_era / 1460 + of_era / 36524 - of_era / 146096) / 365;
    int64_t of_year = of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t from_march = (5 * of_year + 2) / 153;
    model_civil civil;
    civil.day = of_year - (153 * from_march + 2) / 5 + 1;
    civil.month = from_march < 10 ? from_march + 3 : from_march - 9;
    civil.year = year_of_era + era * 400 + (civil.month <= 2 ? 1 : 0);
    return civil;
}

static void check_date(int64_t day) {
    char shown[WORDS_DATE_BYTES];
    char model[MODEL_BYTES];
    model_civil civil = model_civil_of(model_held(day, 0, 84005));
    snprintf(model, sizeof model, "%04lld-%02lld-%02lld", (long long)civil.year, (long long)civil.month, (long long)civil.day);
    require(words_date_text(day, shown, sizeof shown) == WORDS_DATE_BYTES);
    require(memcmp(shown, model, WORDS_DATE_BYTES) == 0);
}

static void check_month(int64_t day) {
    char shown[WORDS_MONTH_BYTES];
    char model[MODEL_BYTES];
    int64_t held = model_held(day, 0, 84005);
    model_civil civil = model_civil_of(held);
    size_t length = words_month_text(day, shown, sizeof shown);
    snprintf(model, sizeof model, "%04lld-%02lld", (long long)civil.year, (long long)civil.month);
    require(length == (civil.year >= 2000 && civil.year <= 2099 ? (size_t)WORDS_MONTH_BYTES : 0u));
    require(length == 0 || memcmp(shown, model, WORDS_MONTH_BYTES) == 0);
}

static void check_time(int64_t utc, int32_t base_offset_s) {
    char shown[WORDS_TIME_BYTES];
    char model[MODEL_BYTES];
    int64_t base = model_held(base_offset_s, -BASE_LIMIT, BASE_LIMIT);
    int64_t held = model_held(utc, base < 0 ? -base : 0, 84006LL * SECONDS_DAY - 1 - base);
    int64_t local = held + eutime_offset_s(held, (int32_t)base);
    model_civil civil = model_civil_of(local / SECONDS_DAY);
    int64_t second = local % SECONDS_DAY;
    snprintf(model, sizeof model, "%04lld-%02lld-%02lld %02lld:%02lld", (long long)civil.year, (long long)civil.month,
             (long long)civil.day, (long long)(second / 3600), (long long)(second % 3600 / 60));
    require(local >= 0 && local < 84006LL * SECONDS_DAY);
    require(words_time_text(utc, base_offset_s, shown, sizeof shown) == WORDS_TIME_BYTES);
    require(memcmp(shown, model, WORDS_TIME_BYTES) == 0);
}

static void check_clock(int64_t utc, int32_t base_offset_s) {
    char shown[WORDS_CLOCK_BYTES];
    char model[MODEL_BYTES];
    int64_t held = model_held(utc, 0, 84006LL * SECONDS_DAY - 1);
    int64_t local = held + eutime_offset_s(held, (int32_t)model_held(base_offset_s, -BASE_LIMIT, BASE_LIMIT));
    int64_t second = (local % SECONDS_DAY + SECONDS_DAY) % SECONDS_DAY;
    snprintf(model, sizeof model, "%02lld:%02lld", (long long)(second / 3600), (long long)(second % 3600 / 60));
    require(words_clock_text(utc, base_offset_s, shown, sizeof shown) == WORDS_CLOCK_BYTES);
    require(memcmp(shown, model, WORDS_CLOCK_BYTES) == 0);
}

static int model_cents(char *model, size_t capacity, int64_t cents) {
    uint64_t size = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    return snprintf(model, capacity, "%s%llu.%02llu", cents < 0 ? "-" : "", (unsigned long long)(size / 100u),
                    (unsigned long long)(size % 100u));
}

static void check_cents(int64_t cents) {
    char shown[WORDS_CENTS_BYTES];
    char model[MODEL_BYTES];
    int length = model_cents(model, sizeof model, cents);
    require(words_cents_text(cents, shown, sizeof shown) == (size_t)length);
    require(memcmp(shown, model, (size_t)length) == 0);
}

static const char *rendered(void (*write)(rows *, const void *), const void *subject) {
    static unsigned char tail[TEXT_BYTES];
    static char text_storage[TEXT_BYTES];
    rows builder = {.bytes = tail, .capacity = sizeof tail};
    core_buf_t text;
    write(&builder, subject);
    require(!builder.overflow && core_buf_init(&text, text_storage, sizeof text_storage));
    require(rows_render(tail, builder.used, &text) == ROWS_RENDERED);
    return core_buf_cstr(&text);
}

static void write_count(rows *builder, const void *subject) {
    static const words_noun noun = {.one = "item", .many = "items"};
    words_put_count(builder, 1, *(const uint64_t *)subject, &noun);
}

static void write_hours(rows *builder, const void *subject) {
    words_put_hours_minutes(builder, 1, *(const int64_t *)subject);
}

static void check_words(uint64_t count, int64_t minutes) {
    char model[MODEL_BYTES];
    uint64_t size = minutes < 0 ? (uint64_t)0 - (uint64_t)minutes : (uint64_t)minutes;
    snprintf(model, sizeof model, "%llu %s", (unsigned long long)count, count == 1u ? "item" : "items");
    require(strcmp(rendered(write_count, &count), model) == 0);
    snprintf(model, sizeof model, "%s%llu:%02llu", minutes < 0 ? "-" : "", (unsigned long long)(size / 60u),
             (unsigned long long)(size % 60u));
    require(strcmp(rendered(write_hours, &minutes), model) == 0);
}

typedef struct money_subject {
    int64_t cents;
    uint16_t currency;
} money_subject;

static const uint16_t model_numbers[] = {978, 975, 840, 826, 756, 946, 985, 203, 348, 752, 208, 578, 949};

static const char *model_code(uint16_t currency) {
    static const char *const codes[] = {"EUR", "BGN", "USD", "GBP", "CHF", "RON", "PLN", "CZK", "HUF", "SEK", "DKK", "NOK", "TRY"};
    for (size_t row = 0; row < sizeof model_numbers / sizeof model_numbers[0]; row++) {
        if (model_numbers[row] == currency) return codes[row];
    }
    return NULL;
}

static void write_money(rows *builder, const void *subject) {
    const money_subject *money = subject;
    words_put_money(builder, 1, money->cents, money->currency);
}

static void write_signed_and_euro(rows *builder, const void *subject) {
    const money_subject *money = subject;
    words_put_signed(builder, 1, money->cents);
    rows_literal(builder, "|");
    words_put_euro(builder, 1, money->cents);
}

static void check_money(int64_t cents, uint16_t currency) {
    money_subject subject = {.cents = cents, .currency = currency};
    static char amount[MODEL_BYTES];
    static char tail[MODEL_BYTES];
    static char model[3 * MODEL_BYTES];
    int64_t euro = 0;
    tail[0] = '\0';
    model_cents(amount, sizeof amount, cents);
    if (currency != EURO_CURRENCY_EUR && !euro_from_cents(cents, currency, &euro)) snprintf(tail, sizeof tail, " (no euro value)");
    if (currency != EURO_CURRENCY_EUR && euro_from_cents(cents, currency, &euro)) {
        snprintf(tail, sizeof tail, " (");
        model_cents(tail + 2, sizeof tail - 2, euro);
        strcat(tail, " EUR)");
    }
    if (model_code(currency) != NULL) snprintf(model, sizeof model, "%s %s%s", amount, model_code(currency), tail);
    if (model_code(currency) == NULL) snprintf(model, sizeof model, "%s currency %u%s", amount, (unsigned)currency, tail);
    require(strcmp(rendered(write_money, &subject), model) == 0);
    snprintf(model, sizeof model, "%s%s|%s EUR", cents >= 0 ? "+" : "", amount, amount);
    require(strcmp(rendered(write_signed_and_euro, &subject), model) == 0);
}

static void check_uuid(const uint8_t *identity) {
    char shown[WORDS_UUID_BYTES];
    char model[MODEL_BYTES];
    size_t length = 0;
    for (size_t index = 0; index < WORDS_IDENTITY_BYTES; index++) {
        if (index == 4 || index == 6 || index == 8 || index == 10) model[length++] = '-';
        length += (size_t)snprintf(model + length, sizeof model - length, "%02x", identity[index]);
    }
    require(words_uuid_text(identity, shown, sizeof shown) == WORDS_UUID_BYTES && length == WORDS_UUID_BYTES);
    require(memcmp(shown, model, WORDS_UUID_BYTES) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t input[INPUT_BYTES] = {0};
    memcpy(input, data, size < sizeof input ? size : sizeof input);
    int64_t number = (int64_t)bits_of(input, 8);
    int64_t small = (int64_t)(int32_t)bits_of(input + 8, 4);
    int32_t base_offset_s = (int32_t)bits_of(input + 12, 4);
    int32_t near_base = (int32_t)(base_offset_s % (2 * BASE_LIMIT + 1));
    check_date(number);
    check_date(small);
    check_month(small);
    check_time(number, base_offset_s);
    check_time(small * 2000, near_base);
    check_clock(small * 2000, base_offset_s);
    check_cents(number);
    check_words(bits_of(input + 16, 8), number);
    check_uuid(input + 12);
    check_money(number % 3 == 0 ? small : number, (uint16_t)bits_of(input + 24, 2) % 1000u);
    check_money(small, model_numbers[bits_of(input + 26, 1) % (sizeof model_numbers / sizeof model_numbers[0])]);
    return 0;
}
