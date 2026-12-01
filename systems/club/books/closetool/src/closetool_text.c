#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_internal.h"

enum {
    MONTH_TEXT_BYTES = 8,
    FIRST_SHOWN_DAY = 0,
    LAST_SHOWN_DAY = 84005,
    BYTE_FIRST_PRINTABLE = 0x20,
    BYTE_DELETE = 0x7F,
    TENS = 10,
    DAY_S = 86400,
    HOUR_S = 3600,
    MINUTE_S = 60,
    AMOUNT_TEXT_BYTES = 24
};

void closetool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void closetool_put_line(core_buf_t *text, const char *line) {
    closetool_put(text, line);
    core_buf_put_char(text, '\n');
}

void closetool_put_str(core_buf_t *text, core_str_t value) {
    core_buf_put_str(text, value);
}

bool closetool_fail(core_buf_t *text, const char *message) {
    closetool_put_line(text, message);
    return false;
}

void closetool_put_u64(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
}

void closetool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    closetool_put(text, count == 1u ? one : many);
}

int64_t closetool_magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static uint64_t unsigned_size(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static void put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + (value / TENS) % TENS));
    core_buf_put_char(text, (char)('0' + value % TENS));
}

void closetool_put_amount(core_buf_t *text, int64_t cents) {
    uint64_t size = unsigned_size(cents);
    if (cents < 0) core_buf_put_char(text, '-');
    core_buf_put_u64(text, size / CLOSETOOL_CENTS_PER_UNIT);
    core_buf_put_char(text, '.');
    put_two_digits(text, size % CLOSETOOL_CENTS_PER_UNIT);
}

void closetool_put_eur(core_buf_t *text, int64_t cents) {
    closetool_put_amount(text, cents);
    closetool_put(text, " EUR");
}

void closetool_put_money(core_buf_t *text, int64_t cents, uint16_t currency) {
    int64_t euro = 0;
    closetool_put_amount(text, cents);
    core_buf_put_char(text, ' ');
    core_buf_put_str(text, invoices_currency_code(currency));
    if (currency == CLOSETOOL_EUR) return;
    if (!invoices_to_euro(cents, currency, &euro)) {
        closetool_put(text, " (no euro value)");
        return;
    }
    closetool_put(text, " (");
    closetool_put_eur(text, euro);
    core_buf_put_char(text, ')');
}

void closetool_put_rate(core_buf_t *text, uint16_t rate) {
    core_buf_put_u64(text, rate / CLOSETOOL_CENTS_PER_UNIT);
    core_buf_put_char(text, '.');
    put_two_digits(text, rate % CLOSETOOL_CENTS_PER_UNIT);
}

static int32_t shown_day(int32_t day) {
    if (day < FIRST_SHOWN_DAY) return FIRST_SHOWN_DAY;
    return day > LAST_SHOWN_DAY ? LAST_SHOWN_DAY : day;
}

void closetool_put_date(core_buf_t *text, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(shown_day(day), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void closetool_put_month(core_buf_t *text, int32_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t written = eutime_month_to_text(eutime_month_first(shown_day(day)), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

int32_t closetool_local_day(int64_t utc) {
    return eutime_local_day(utc, CLUB_UTC_OFFSET_S);
}

void closetool_put_clock(core_buf_t *text, int64_t utc) {
    int64_t local = utc + eutime_offset_s(utc, CLUB_UTC_OFFSET_S);
    int64_t second = local % DAY_S;
    if (second < 0) second += DAY_S;
    put_two_digits(text, (uint64_t)(second / HOUR_S));
    core_buf_put_char(text, ':');
    put_two_digits(text, (uint64_t)(second % HOUR_S / MINUTE_S));
}

void closetool_put_person(core_buf_t *text, const closetool_run_t *run, uint32_t person) {
    core_str_t name;
    if (person == 0) {
        closetool_put(text, "nobody");
        return;
    }
    name = run->people == NULL ? core_str_from_cstr("") : people_name(run->people, person);
    if (name.len > 0) {
        core_buf_put_str(text, name);
        return;
    }
    closetool_put(text, "person ");
    core_buf_put_u64(text, person);
}

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

static char shown_byte(char byte) {
    unsigned char value = (unsigned char)byte;
    return value < BYTE_FIRST_PRINTABLE || value == BYTE_DELETE ? '?' : byte;
}

void closetool_put_arg_name(core_buf_t *text, core_str_t name) {
    size_t shown = name.len, position;
    if (shown > CLOSETOOL_ARG_NAME_SHOWN) {
        shown = CLOSETOOL_ARG_NAME_SHOWN;
        while (shown > 0 && continues_character(name.ptr[shown])) shown--;
    }
    for (position = 0; position < shown; position++) core_buf_put_char(text, shown_byte(name.ptr[position]));
}

void closetool_put_padded(core_buf_t *text, const char *label, size_t width) {
    size_t length = core_str_from_cstr(label).len;
    closetool_put(text, label);
    while (length++ < width) core_buf_put_char(text, ' ');
}

void closetool_put_column(core_buf_t *text, int64_t cents, bool applies) {
    char shown[AMOUNT_TEXT_BYTES];
    core_buf_t figure;
    size_t length;
    if (!core_buf_init(&figure, shown, sizeof shown)) return;
    if (applies) {
        closetool_put_amount(&figure, cents);
    } else {
        core_buf_put_char(&figure, '-');
    }
    for (length = core_buf_len(&figure); length < CLOSETOOL_FIGURE_COLUMN; length++) core_buf_put_char(text, ' ');
    core_buf_put_str(text, core_buf_str(&figure));
}

size_t closetool_bounded(const char *bytes, size_t cap) {
    size_t length = 0;
    while (length < cap && bytes[length] != 0) length++;
    return length;
}
