#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/view_list/src/view_list_glue.h"

int64_t view_list_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / VIEW_LIST_MICROSECONDS;
}

int64_t view_list_add(int64_t left, int64_t right) {
    if (right > 0 && left > INT64_MAX - right) return INT64_MAX;
    if (right < 0 && left < INT64_MIN - right) return INT64_MIN;
    return left + right;
}

void view_list_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, VIEW_LIST_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

void view_list_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, VIEW_LIST_KEY_COUNT, value);
}

void view_list_put_id(rows *builder, uint64_t value) {
    rows_unsigned(builder, VIEW_LIST_KEY_ID, value);
}

static int32_t view_list_shown_day(int64_t day) {
    if (day < 0) return 0;
    return day > VIEW_LIST_LAST_DAY ? VIEW_LIST_LAST_DAY : (int32_t)day;
}

void view_list_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(view_list_shown_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_LIST_KEY_DATE, (core_str_t){shown, length});
}

static void view_list_two_digits(char *place, int64_t value) {
    place[0] = (char)('0' + (value / 10) % 10);
    place[1] = (char)('0' + value % 10);
}

void view_list_put_time(rows *builder, int64_t utc) {
    const int64_t last = (int64_t)VIEW_LIST_LAST_DAY * VIEW_LIST_SECONDS_PER_DAY;
    int64_t clamped = utc < 0 ? 0 : (utc > last ? last : utc);
    int32_t day = eutime_local_day(clamped, MONEY_INVOICES_UTC_OFFSET_S);
    int64_t second = clamped + eutime_offset_s(clamped, MONEY_INVOICES_UTC_OFFSET_S) - (int64_t)day * VIEW_LIST_SECONDS_PER_DAY;
    char shown[VIEW_LIST_TIME_BYTES];
    size_t length = eutime_day_to_text(day, shown, EUTIME_DAY_TEXT_BYTES);
    shown[length] = ' ';
    view_list_two_digits(shown + length + 1, second / VIEW_LIST_SECONDS_PER_HOUR);
    shown[length + 3] = ':';
    view_list_two_digits(shown + length + 4, (second % VIEW_LIST_SECONDS_PER_HOUR) / VIEW_LIST_SECONDS_PER_MINUTE);
    rows_text(builder, VIEW_LIST_KEY_TIME, (core_str_t){shown, length + 6});
}

void view_list_put_cents(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_LIST_KEY_AMOUNT, cents);
}

void view_list_put_euro(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_LIST_KEY_AMOUNT, cents);
    rows_literal(builder, " EUR");
}

void view_list_put_currency(rows *builder, uint16_t currency) {
    core_str_t code = view_list_currency_code(currency);
    char digits[3];
    if (currency == 0) {
        rows_literal(builder, "(currency not read)");
    } else if (code.len > 0) {
        rows_text(builder, VIEW_LIST_KEY_CODE, code);
    } else {
        digits[0] = (char)('0' + (currency / 100) % 10);
        digits[1] = (char)('0' + (currency / 10) % 10);
        digits[2] = (char)('0' + currency % 10);
        rows_text(builder, VIEW_LIST_KEY_CODE, (core_str_t){digits, sizeof digits});
    }
}

void view_list_put_amount(rows *builder, int64_t cents, uint16_t currency, bool with_euro) {
    int64_t euro = 0;
    view_list_put_cents(builder, cents);
    rows_literal(builder, " ");
    view_list_put_currency(builder, currency);
    if (!with_euro || currency == EURO_CURRENCY_EUR || !euro_from_cents(cents, currency, &euro)) return;
    rows_literal(builder, " (");
    view_list_put_euro(builder, euro);
    rows_literal(builder, ")");
}

void view_list_put_hex(rows *builder, const uint8_t *bytes, size_t count) {
    static const char digits[] = "0123456789abcdef";
    char shown[VIEW_LIST_CHECKSUM_HEX];
    for (size_t index = 0; index < count && index < sizeof shown / 2u; index++) {
        shown[2u * index] = digits[bytes[index] >> 4];
        shown[2u * index + 1u] = digits[bytes[index] & 15u];
    }
    rows_text(builder, VIEW_LIST_KEY_HASH, (core_str_t){shown, count * 2u < sizeof shown ? count * 2u : sizeof shown});
}

void view_list_put_user(rows *builder, core_str_t value) {
    rows_text(builder, VIEW_LIST_KEY_TEXT, value);
}

void view_list_put_or(rows *builder, core_str_t value, bool missing, const char *fallback) {
    if (missing) {
        rows_literal(builder, "(incomplete)");
    } else if (value.len > 0) {
        view_list_put_user(builder, value);
    } else {
        rows_literal(builder, fallback);
    }
}

void view_list_put_person(rows *builder, const view_list_subject *subject, uint32_t person) {
    core_str_t name = money_venue_person_name(subject->venue, person);
    if (name.len > 0) {
        rows_text(builder, VIEW_LIST_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, VIEW_LIST_KEY_ID, person);
}

void view_list_put_field_names(rows *builder, uint32_t fields) {
    bool first = true;
    for (uint8_t field = 1; field <= INVOICES_FIELD_PERSON_NOTE; field++) {
        if ((fields & (1u << (field - 1u))) == 0) continue;
        if (!first) rows_literal(builder, ", ");
        rows_text(builder, VIEW_LIST_KEY_TEXT, view_list_field_name(field));
        first = false;
    }
}
