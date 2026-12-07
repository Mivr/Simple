#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/euro/euro.h"
#include "systems/money/books/view_match/tests/view_match_model.h"

enum { CODES = 13, DAY_LAST = 84005, NUMBER_BYTES = 32 };

static char buffer[MODEL_TEXT_BYTES];
static size_t used;

static const struct {
    uint16_t number;
    const char *code;
} codes[CODES] = {{978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
                  {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"}};

void match_model_reset(void) {
    used = 0;
    buffer[0] = 0;
}

void model_put_bytes(const void *bytes, size_t length) {
    if (length == 0 || used + length >= sizeof buffer) return;
    memcpy(buffer + used, bytes, length);
    used += length;
    buffer[used] = 0;
}

void match_model_put(const char *literal) {
    model_put_bytes(literal, strlen(literal));
}

void match_model_u64(uint64_t value) {
    char digits[NUMBER_BYTES];
    int length = snprintf(digits, sizeof digits, "%llu", (unsigned long long)value);
    model_put_bytes(digits, (size_t)length);
}

void match_model_cents(int64_t cents) {
    char digits[NUMBER_BYTES];
    uint64_t magnitude = cents < 0 ? 0u - (uint64_t)cents : (uint64_t)cents;
    int length = snprintf(digits, sizeof digits, "%s%llu.%02llu", cents < 0 ? "-" : "", (unsigned long long)(magnitude / 100u),
                          (unsigned long long)(magnitude % 100u));
    model_put_bytes(digits, (size_t)length);
}

static int32_t clamp_day(int64_t day) {
    if (day < 0) return 0;
    return day > DAY_LAST ? DAY_LAST : (int32_t)day;
}

void match_model_date(int64_t day) {
    char text[16];
    size_t length = eutime_day_to_text(clamp_day(day), text, sizeof text);
    model_put_bytes(text, length);
}

void match_model_month(int64_t day) {
    char text[16];
    size_t length = eutime_month_to_text(eutime_month_first(clamp_day(day)), text, sizeof text);
    model_put_bytes(text, length);
}

static void model_code(uint16_t currency) {
    for (size_t place = 0; place < CODES; place++) {
        if (codes[place].number == currency) {
            match_model_put(codes[place].code);
            return;
        }
    }
    match_model_put("currency ");
    match_model_u64(currency);
}

static void model_sum(int64_t cents, uint16_t currency) {
    match_model_cents(cents);
    match_model_put(" ");
    model_code(currency);
}

void model_eur(int64_t cents) {
    match_model_cents(cents);
    match_model_put(" EUR");
}

void match_model_money(int64_t cents, uint16_t currency) {
    int64_t euro = 0;
    model_sum(cents, currency);
    if (currency == 978) return;
    if (!euro_from_cents(cents, currency, &euro)) {
        match_model_put(" (no euro value)");
        return;
    }
    match_model_put(" (");
    match_model_cents(euro);
    match_model_put(" EUR)");
}

void match_model_count(uint64_t count, const char *one, const char *many) {
    match_model_u64(count);
    match_model_put(" ");
    match_model_put(count == 1u ? one : many);
}

size_t match_model_length(void) {
    return used;
}

void match_model_truncate(size_t length) {
    used = length;
    buffer[used] = 0;
}

const char *match_model_chars(void) {
    return buffer;
}

int64_t match_model_add(int64_t first, int64_t second) {
    int64_t sum;
    if (!__builtin_add_overflow(first, second, &sum)) return sum;
    return second > 0 ? INT64_MAX : INT64_MIN;
}

int64_t match_model_subtract(int64_t first, int64_t second) {
    int64_t difference;
    if (!__builtin_sub_overflow(first, second, &difference)) return difference;
    return second < 0 ? INT64_MAX : INT64_MIN;
}

int64_t model_magnitude(int64_t value) {
    if (value == INT64_MIN) return INT64_MAX;
    return value < 0 ? -value : value;
}

uint16_t match_model_currency(const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    return held == NULL ? 978u : held->currency;
}

void model_label(const bankbook_book *book, uint32_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (held == NULL) {
        match_model_put("account ");
        match_model_u64(account);
        return;
    }
    model_put_bytes(held->label, held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX);
}

void model_of_label(const bankbook_book *book, uint32_t account) {
    if (account == 0u) return;
    match_model_put(" of ");
    model_label(book, account);
}
