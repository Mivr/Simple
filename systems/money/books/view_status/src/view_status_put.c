#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/euro/euro.h"
#include "systems/money/books/view_status/src/view_status_glue.h"

enum { MONTH_TEXT_BYTES = 8, CODE_ROWS = 13, DAY_SECONDS = 86400, HOUR_SECONDS = 3600, MINUTE_SECONDS = 60, TENS = 10 };

typedef struct {
    uint16_t number;
    char code[4];
} view_status_currency_row;

static const int64_t view_status_last_utc = 7258118399;

static const view_status_currency_row view_status_currencies[CODE_ROWS] = {
    {978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
    {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"},
};

int32_t view_status_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > VIEW_STATUS_LAST_DAY ? VIEW_STATUS_LAST_DAY : (int32_t)day;
}

void view_status_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(view_status_clamped_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_STATUS_KEY_DATE, (core_str_t){shown, length});
}

void view_status_put_month(rows *builder, int64_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(view_status_clamped_day(day)), shown, sizeof shown);
    rows_text(builder, VIEW_STATUS_KEY_DATE, (core_str_t){shown, length});
}

void view_status_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, value);
}

void view_status_put_euro(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_STATUS_KEY_AMOUNT, cents);
    rows_literal(builder, " EUR");
}

static void view_status_put_code(rows *builder, uint16_t currency) {
    for (size_t row = 0; row < CODE_ROWS; row++) {
        if (view_status_currencies[row].number != currency) continue;
        rows_text(builder, VIEW_STATUS_KEY_TEXT, core_str_from_cstr(view_status_currencies[row].code));
        return;
    }
}

void view_status_put_money(rows *builder, int64_t cents, uint16_t currency) {
    int64_t euro = 0;
    rows_cents(builder, VIEW_STATUS_KEY_AMOUNT, cents);
    rows_literal(builder, " ");
    view_status_put_code(builder, currency);
    if (currency == VIEW_STATUS_CURRENCY_EUR) return;
    if (!euro_from_cents(cents, currency, &euro)) {
        rows_literal(builder, " (no euro value)");
        return;
    }
    rows_literal(builder, " (");
    view_status_put_euro(builder, euro);
    rows_literal(builder, ")");
}

void view_status_put_count(rows *builder, uint64_t count, const view_status_noun *noun) {
    view_status_put_number(builder, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? noun->one : noun->many);
}

static void view_status_put_two(char *out, int64_t value) {
    out[0] = (char)('0' + (value / TENS) % TENS);
    out[1] = (char)('0' + value % TENS);
}

void view_status_put_clock(rows *builder, int64_t utc) {
    int64_t held = utc < 0 ? 0 : (utc > view_status_last_utc ? view_status_last_utc : utc);
    int64_t second = (held + eutime_offset_s(held, VIEW_STATUS_UTC_OFFSET_S)) % DAY_SECONDS;
    char shown[5];
    view_status_put_two(shown, second / HOUR_SECONDS);
    shown[2] = ':';
    view_status_put_two(shown + 3, second % HOUR_SECONDS / MINUTE_SECONDS);
    rows_text(builder, VIEW_STATUS_KEY_TEXT, (core_str_t){shown, sizeof shown});
}

void view_status_put_person(rows *builder, const money_venue_venue *venue, uint32_t person) {
    core_str_t name;
    if (person == 0u) {
        rows_literal(builder, "nobody");
        return;
    }
    name = money_venue_person_name(venue, person);
    if (name.len > 0u) {
        rows_text(builder, VIEW_STATUS_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    view_status_put_number(builder, person);
}

void view_status_put_account(rows *builder, const bankbook_book *book, uint8_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (held == NULL || held->label_len == 0u) {
        rows_literal(builder, "account ");
        view_status_put_number(builder, account);
        return;
    }
    rows_text(builder, VIEW_STATUS_KEY_LABEL,
              (core_str_t){held->label, held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX});
}

void view_status_put_device(rows *builder, const fiscal_book *book, uint8_t device) {
    const books_fiscal_device_set *held = fiscal_device(book, device);
    if (held == NULL || held->label_len == 0u) {
        rows_literal(builder, "device ");
        view_status_put_number(builder, device);
        return;
    }
    rows_text(builder, VIEW_STATUS_KEY_LABEL,
              (core_str_t){held->label, held->label_len < BOOKS_DEVICE_LABEL_MAX ? held->label_len : BOOKS_DEVICE_LABEL_MAX});
}

void view_status_put_item_name(rows *builder, uint8_t item) {
    rows_text(builder, VIEW_STATUS_KEY_LABEL, monthend_item_name(item));
}

void view_status_put_kind(rows *builder, uint8_t kind) {
    rows_literal(builder, kind == BOOKS_REPORT_VAT ? "vat" : "payments");
}

uint16_t view_status_currency_of(const bankbook_book *book, uint8_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    return held == NULL ? (uint16_t)VIEW_STATUS_CURRENCY_EUR : held->currency;
}

core_str_t view_status_note_of(const char *bytes, size_t cap) {
    const char *stop = memchr(bytes, 0, cap);
    return (core_str_t){bytes, stop == NULL ? cap : (size_t)(stop - bytes)};
}
