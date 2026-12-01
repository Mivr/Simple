#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_internal.h"

enum {
    MONTH_TEXT_BYTES = 8,
    FIRST_SHOWN_DAY = 0,
    LAST_SHOWN_DAY = 84005,
    BYTE_FIRST_PRINTABLE = 0x20,
    BYTE_DELETE = 0x7F
};

void booktool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void booktool_put_line(core_buf_t *text, const char *line) {
    booktool_put(text, line);
    core_buf_put_char(text, '\n');
}

bool booktool_fail(core_buf_t *text, const char *message) {
    booktool_put_line(text, message);
    return false;
}

void booktool_put_u64(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
}

void booktool_put_count(core_buf_t *text, uint64_t count, booktool_noun_t noun) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    booktool_put(text, count == 1u ? noun.one : noun.many);
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

void booktool_put_amount(core_buf_t *text, int64_t cents) {
    uint64_t size = magnitude(cents), fraction = size % BOOKTOOL_CENTS_PER_UNIT;
    if (cents < 0) core_buf_put_char(text, '-');
    core_buf_put_u64(text, size / BOOKTOOL_CENTS_PER_UNIT);
    core_buf_put_char(text, '.');
    core_buf_put_char(text, (char)('0' + fraction / 10u));
    core_buf_put_char(text, (char)('0' + fraction % 10u));
}

void booktool_put_code(core_buf_t *text, uint16_t currency) {
    core_str_t code = invoices_currency_code(currency);
    if (code.len > 0) {
        core_buf_put_str(text, code);
        return;
    }
    booktool_put(text, "currency ");
    core_buf_put_u64(text, currency);
}

void booktool_put_sum(core_buf_t *text, int64_t cents, uint16_t currency) {
    booktool_put_amount(text, cents);
    core_buf_put_char(text, ' ');
    booktool_put_code(text, currency);
}

void booktool_put_money(core_buf_t *text, int64_t cents, uint16_t currency) {
    int64_t euro = 0;
    booktool_put_sum(text, cents, currency);
    if (currency == BOOKTOOL_CURRENCY_EUR) return;
    if (!invoices_to_euro(cents, currency, &euro)) {
        booktool_put(text, " (no euro value)");
        return;
    }
    booktool_put(text, " (");
    booktool_put_amount(text, euro);
    booktool_put(text, " EUR)");
}

static int32_t shown_day(int32_t day) {
    if (day < FIRST_SHOWN_DAY) return FIRST_SHOWN_DAY;
    return day > LAST_SHOWN_DAY ? LAST_SHOWN_DAY : day;
}

void booktool_put_date(core_buf_t *text, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(shown_day(day), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void booktool_put_month(core_buf_t *text, int32_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t written = eutime_month_to_text(eutime_month_first(shown_day(day)), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void booktool_put_label(core_buf_t *text, const bankbook_slice_t *book, uint8_t account) {
    const bankbook_account_t *held = bankbook_account(book, account);
    if (held != NULL) {
        core_buf_put(text, held->label, held->label_len);
        return;
    }
    booktool_put(text, "account ");
    core_buf_put_u64(text, account);
}

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

static char shown_byte(char byte) {
    unsigned char value = (unsigned char)byte;
    return value < BYTE_FIRST_PRINTABLE || value == BYTE_DELETE ? '?' : byte;
}

void booktool_put_arg_name(core_buf_t *text, core_str_t name) {
    size_t shown = name.len, position;
    if (shown > BOOKTOOL_ARG_NAME_SHOWN) {
        shown = BOOKTOOL_ARG_NAME_SHOWN;
        while (shown > 0 && continues_character(name.ptr[shown])) shown--;
    }
    for (position = 0; position < shown; position++) core_buf_put_char(text, shown_byte(name.ptr[position]));
}
