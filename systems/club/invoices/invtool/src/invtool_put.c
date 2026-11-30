#include "lib/fmt/eutime/eutime.h"
#include "systems/club/invoices/invtool/src/invtool_internal.h"

enum {
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    FIRST_SHOWN_DAY = 0,
    LAST_SHOWN_DAY = 84005,
    BYTE_FIRST_PRINTABLE = 0x20,
    BYTE_DELETE = 0x7F,
    NIBBLE_BITS = 4,
    NIBBLE_MASK = 0x0F
};

static const char hex_digits[] = "0123456789abcdef";

void invtool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void invtool_put_str(core_buf_t *text, core_str_t value) {
    core_buf_put_str(text, value);
}

void invtool_put_u64(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
}

void invtool_end_line(core_buf_t *text) {
    core_buf_put_char(text, '\n');
}

void invtool_put_line(core_buf_t *text, const char *line) {
    invtool_put(text, line);
    invtool_end_line(text);
}

bool invtool_fail(core_buf_t *text, const char *message) {
    invtool_put_line(text, message);
    return false;
}

void invtool_put_count(core_buf_t *text, uint64_t count, invtool_noun_t noun) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    invtool_put(text, count == 1u ? noun.one : noun.many);
}

static void put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + (value / 10u) % 10u));
    core_buf_put_char(text, (char)('0' + value % 10u));
}

static int32_t shown_day(int64_t day) {
    if (day < FIRST_SHOWN_DAY) return FIRST_SHOWN_DAY;
    return day > LAST_SHOWN_DAY ? LAST_SHOWN_DAY : (int32_t)day;
}

void invtool_put_date(core_buf_t *text, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(shown_day(day), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void invtool_put_time(core_buf_t *text, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : utc;
    int32_t day;
    int64_t second;
    if (clamped > (int64_t)LAST_SHOWN_DAY * SECONDS_PER_DAY) clamped = (int64_t)LAST_SHOWN_DAY * SECONDS_PER_DAY;
    day = eutime_local_day(clamped, CLUB_UTC_OFFSET_S);
    second = clamped + eutime_offset_s(clamped, CLUB_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    invtool_put_date(text, day);
    core_buf_put_char(text, ' ');
    put_two_digits(text, (uint64_t)(second / SECONDS_PER_HOUR));
    core_buf_put_char(text, ':');
    put_two_digits(text, (uint64_t)((second % SECONDS_PER_HOUR) / SECONDS_PER_MINUTE));
}

void invtool_put_person(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t person) {
    core_str_t name = people_name(ctx->people, person);
    if (name.len > 0) {
        core_buf_put_str(text, name);
        return;
    }
    invtool_put(text, "person ");
    core_buf_put_u64(text, person);
}

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

static char shown_byte(char byte) {
    unsigned char value = (unsigned char)byte;
    return value < BYTE_FIRST_PRINTABLE || value == BYTE_DELETE ? '?' : byte;
}

void invtool_put_arg_name(core_buf_t *text, core_str_t name) {
    size_t shown = name.len, position;
    if (shown > INVTOOL_ARG_NAME_SHOWN) {
        shown = INVTOOL_ARG_NAME_SHOWN;
        while (shown > 0 && continues_character(name.ptr[shown])) shown--;
    }
    for (position = 0; position < shown; position++) core_buf_put_char(text, shown_byte(name.ptr[position]));
}

void invtool_put_hex(core_buf_t *text, const uint8_t *bytes, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        core_buf_put_char(text, hex_digits[bytes[position] >> NIBBLE_BITS]);
        core_buf_put_char(text, hex_digits[bytes[position] & NIBBLE_MASK]);
    }
}

void invtool_put_or(core_buf_t *text, core_str_t value, bool waiting, const char *fallback) {
    if (waiting) {
        invtool_put(text, "(incomplete)");
    } else if (value.len > 0) {
        core_buf_put_str(text, value);
    } else {
        invtool_put(text, fallback);
    }
}

void invtool_put_field_names(core_buf_t *text, uint32_t fields) {
    bool first = true;
    uint8_t field;
    for (field = 1; field <= INVOICES_FIELD_PERSON_NOTE; field++) {
        if ((fields & (1u << (field - 1u))) == 0) continue;
        if (!first) invtool_put(text, ", ");
        invtool_put_str(text, invoices_field_name(field));
        first = false;
    }
}

void invtool_put_ids(core_buf_t *text, const uint32_t *ids, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (position > 0) invtool_put(text, ", ");
        core_buf_put_u64(text, ids[position]);
    }
}

size_t invtool_measure_end(core_buf_t *text, size_t mark) {
    size_t bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}
