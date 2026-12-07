#include "lib/view/words/words.h"

#include "lib/fmt/euro/euro.h"

enum { CODE_ROWS = 13, CENTS_PER_UNIT = 100, DECIMAL = 10, DIGITS_MOST = 20 };

typedef struct words_currency_row {
    uint16_t number;
    char code[4];
} words_currency_row;

static const words_currency_row words_currencies[CODE_ROWS] = {
    {978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
    {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"},
};

core_str_t words_currency_code(uint16_t currency) {
    for (size_t row = 0; row < CODE_ROWS; row++) {
        if (words_currencies[row].number == currency) return core_str_from_cstr(words_currencies[row].code);
    }
    return (core_str_t){NULL, 0};
}

static size_t words_digits(uint64_t value, char *place) {
    char reversed[DIGITS_MOST];
    size_t count = 0;
    do {
        reversed[count++] = (char)('0' + value % DECIMAL);
        value /= DECIMAL;
    } while (value != 0);
    for (size_t index = 0; index < count; index++) place[index] = reversed[count - 1 - index];
    return count;
}

size_t words_cents_text(int64_t cents, char *place, size_t capacity) {
    uint64_t size = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    uint64_t fraction = size % CENTS_PER_UNIT;
    size_t length = 0;
    if (place == NULL || capacity < WORDS_CENTS_BYTES) return 0;
    if (cents < 0) place[length++] = '-';
    length += words_digits(size / CENTS_PER_UNIT, place + length);
    place[length++] = '.';
    place[length++] = (char)('0' + fraction / DECIMAL);
    place[length++] = (char)('0' + fraction % DECIMAL);
    return length;
}

void words_put_count(rows *builder, uint8_t key, uint64_t count, const words_noun *noun) {
    rows_unsigned(builder, key, count);
    rows_literal(builder, " ");
    if (noun != NULL) rows_literal(builder, count == 1u ? noun->one : noun->many);
}

void words_put_euro(rows *builder, uint8_t key, int64_t cents) {
    rows_cents(builder, key, cents);
    rows_literal(builder, " EUR");
}

void words_put_signed(rows *builder, uint8_t key, int64_t cents) {
    if (cents >= 0) rows_literal(builder, "+");
    rows_cents(builder, key, cents);
}

void words_put_code(rows *builder, uint8_t key, uint16_t currency) {
    core_str_t code = words_currency_code(currency);
    if (code.len > 0) {
        rows_text(builder, key, code);
        return;
    }
    rows_literal(builder, "currency ");
    rows_unsigned(builder, key, currency);
}

void words_put_sum(rows *builder, uint8_t key, int64_t cents, uint16_t currency) {
    rows_cents(builder, key, cents);
    rows_literal(builder, " ");
    words_put_code(builder, key, currency);
}

static void words_put_in_euro(rows *builder, uint8_t key, int64_t cents, uint16_t currency) {
    int64_t euro = 0;
    if (currency == EURO_CURRENCY_EUR) return;
    if (!euro_from_cents(cents, currency, &euro)) {
        rows_literal(builder, " (no euro value)");
        return;
    }
    rows_literal(builder, " (");
    rows_cents(builder, key, euro);
    rows_literal(builder, " EUR)");
}

void words_put_money(rows *builder, uint8_t key, int64_t cents, uint16_t currency) {
    words_put_sum(builder, key, cents, currency);
    words_put_in_euro(builder, key, cents, currency);
}

void words_put_money_blank_code(rows *builder, uint8_t key, int64_t cents, uint16_t currency) {
    core_str_t code = words_currency_code(currency);
    rows_cents(builder, key, cents);
    rows_literal(builder, " ");
    if (code.len > 0) rows_text(builder, key, code);
    words_put_in_euro(builder, key, cents, currency);
}
