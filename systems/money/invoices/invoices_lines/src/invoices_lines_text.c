#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/euro/euro.h"
#include "lib/view/words/words.h"
#include "systems/money/invoices/invoices_lines/invoices_lines.h"

int64_t invoices_lines_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / INVOICES_LINES_MICROSECONDS;
}

int64_t invoices_lines_add(int64_t left, int64_t right) {
    if (right > 0 && left > INT64_MAX - right) return INT64_MAX;
    if (right < 0 && left < INT64_MIN - right) return INT64_MIN;
    return left + right;
}

void invoices_lines_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    words_put_count(builder, INVOICES_LINES_KEY_COUNT, count, &(words_noun){one, many});
}

void invoices_lines_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, INVOICES_LINES_KEY_COUNT, value);
}

void invoices_lines_put_id(rows *builder, uint64_t value) {
    rows_unsigned(builder, INVOICES_LINES_KEY_ID, value);
}

void invoices_lines_put_date(rows *builder, int64_t day) {
    words_put_date(builder, INVOICES_LINES_KEY_DATE, day);
}

void invoices_lines_put_time(rows *builder, int64_t utc) {
    const int64_t last = (int64_t)INVOICES_LINES_LAST_DAY * INVOICES_LINES_SECONDS_PER_DAY;
    words_put_time(builder, INVOICES_LINES_KEY_TIME, utc > last ? last : utc, MONEY_INVOICES_UTC_OFFSET_S);
}

void invoices_lines_put_cents(rows *builder, int64_t cents) {
    rows_cents(builder, INVOICES_LINES_KEY_AMOUNT, cents);
}

void invoices_lines_put_euro(rows *builder, int64_t cents) {
    words_put_euro(builder, INVOICES_LINES_KEY_AMOUNT, cents);
}

void invoices_lines_put_currency(rows *builder, uint16_t currency) {
    core_str_t code = invoices_lines_currency_code(currency);
    char digits[3];
    if (currency == 0) {
        rows_literal(builder, "(currency not read)");
    } else if (code.len > 0) {
        rows_text(builder, INVOICES_LINES_KEY_CODE, code);
    } else {
        digits[0] = (char)('0' + (currency / 100) % 10);
        digits[1] = (char)('0' + (currency / 10) % 10);
        digits[2] = (char)('0' + currency % 10);
        rows_text(builder, INVOICES_LINES_KEY_CODE, (core_str_t){digits, sizeof digits});
    }
}

void invoices_lines_put_amount(rows *builder, int64_t cents, uint16_t currency, bool with_euro) {
    int64_t euro = 0;
    invoices_lines_put_cents(builder, cents);
    rows_literal(builder, " ");
    invoices_lines_put_currency(builder, currency);
    if (!with_euro || currency == EURO_CURRENCY_EUR || !euro_from_cents(cents, currency, &euro)) return;
    rows_literal(builder, " (");
    invoices_lines_put_euro(builder, euro);
    rows_literal(builder, ")");
}

void invoices_lines_put_hex(rows *builder, const uint8_t *bytes, size_t count) {
    static const char digits[] = "0123456789abcdef";
    char shown[INVOICES_LINES_CHECKSUM_HEX];
    for (size_t index = 0; index < count && index < sizeof shown / 2u; index++) {
        shown[2u * index] = digits[bytes[index] >> 4];
        shown[2u * index + 1u] = digits[bytes[index] & 15u];
    }
    rows_text(builder, INVOICES_LINES_KEY_HASH, (core_str_t){shown, count * 2u < sizeof shown ? count * 2u : sizeof shown});
}

void invoices_lines_put_user(rows *builder, core_str_t value) {
    rows_text(builder, INVOICES_LINES_KEY_TEXT, value);
}

void invoices_lines_put_or(rows *builder, core_str_t value, bool missing, const char *fallback) {
    if (missing) {
        rows_literal(builder, "(incomplete)");
    } else if (value.len > 0) {
        invoices_lines_put_user(builder, value);
    } else {
        rows_literal(builder, fallback);
    }
}

void invoices_lines_put_person(rows *builder, const invoices_lines_world *world, uint32_t person) {
    core_str_t name = money_venue_person_name(world->venue, person);
    if (name.len > 0) {
        rows_text(builder, INVOICES_LINES_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, INVOICES_LINES_KEY_ID, person);
}

void invoices_lines_put_field_names(rows *builder, uint32_t fields) {
    bool first = true;
    for (uint8_t field = 1; field <= INVOICES_FIELD_PERSON_NOTE; field++) {
        if ((fields & (1u << (field - 1u))) == 0) continue;
        if (!first) rows_literal(builder, ", ");
        rows_text(builder, INVOICES_LINES_KEY_TEXT, invoices_lines_field_name(field));
        first = false;
    }
}
