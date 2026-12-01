#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/books/booktool/src/booktool_internal.h"

enum {
    WHOLE_DIGITS_MAX = 9,
    UNIT_DIGITS_MAX = 9,
    CENT_DIGITS_MAX = 2,
    BYTE_DELETE = 0x7F,
    BYTE_FIRST_PRINTABLE = 0x20
};

bool booktool_args_object(const json_value_t *args, core_buf_t *text) {
    if (args == NULL || json_type(args) == JSON_OBJECT) return true;
    return booktool_fail(text, "arguments: give a JSON object.");
}

static bool name_listed(core_str_t key, const char *const *names, size_t n_names) {
    size_t position;
    for (position = 0; position < n_names; position++) {
        if (core_str_eq(key, core_str_from_cstr(names[position]))) return true;
    }
    return false;
}

bool booktool_args_known(const json_value_t *args, const char *prefix, const char *const *names, size_t n_names,
                         core_buf_t *text) {
    char shown[BOOKTOOL_ARG_NAME_SHOWN * 2];
    core_buf_t name;
    size_t position, room;
    for (position = 0; position < json_len(args); position++) {
        core_str_t key = json_key_at(args, position);
        if (name_listed(key, names, n_names)) continue;
        if (!core_buf_init(&name, shown, sizeof shown)) return false;
        booktool_put(&name, prefix);
        room = sizeof shown - 1u - core_buf_len(&name);
        core_buf_put(&name, key.ptr, key.len < room ? key.len : room);
        booktool_put(text, "unknown argument: ");
        booktool_put_arg_name(text, core_buf_str(&name));
        return booktool_fail(text, ".");
    }
    return true;
}

const json_value_t *booktool_arg(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

bool booktool_required(const char *name, core_buf_t *text) {
    booktool_put(text, name);
    return booktool_fail(text, ": required.");
}

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static size_t read_digits(core_str_t number, size_t position, size_t most, uint64_t *value) {
    size_t start = position;
    while (position < number.len && is_digit(number.ptr[position]) && position - start < most) {
        *value = *value * 10u + (uint64_t)(number.ptr[position] - '0');
        position++;
    }
    return position - start;
}

bool booktool_whole_number(const json_value_t *value, uint32_t min, uint32_t max, uint32_t *out) {
    core_str_t number;
    uint64_t whole = 0;
    size_t digits;
    if (!json_number_text(value, &number)) return false;
    digits = read_digits(number, 0, WHOLE_DIGITS_MAX + 1u, &whole);
    if (digits == 0 || digits > WHOLE_DIGITS_MAX || digits != number.len || whole < min || whole > max) return false;
    *out = (uint32_t)whole;
    return true;
}

void booktool_put_bad_whole(core_buf_t *text, const char *name, uint32_t min, uint32_t max) {
    booktool_put(text, name);
    booktool_put(text, ": give a whole number from ");
    core_buf_put_u64(text, min);
    booktool_put(text, " to ");
    core_buf_put_u64(text, max);
    booktool_put_line(text, ".");
}

static bool unsigned_cents(core_str_t number, uint64_t *cents) {
    uint64_t units = 0, fraction = 0;
    size_t position = read_digits(number, 0, UNIT_DIGITS_MAX + 1u, &units), decimals = 0;
    if (position == 0 || position > UNIT_DIGITS_MAX) return false;
    if (position < number.len && number.ptr[position] == '.') {
        decimals = read_digits(number, position + 1u, CENT_DIGITS_MAX + 1u, &fraction);
        if (decimals == 0 || decimals > CENT_DIGITS_MAX) return false;
        position += 1u + decimals;
    }
    if (position != number.len) return false;
    if (decimals == 1) fraction *= 10u;
    *cents = units * BOOKTOOL_CENTS_PER_UNIT + fraction;
    return true;
}

bool booktool_cents(const json_value_t *value, int64_t max_cents, int64_t *cents) {
    core_str_t number;
    uint64_t size = 0;
    bool negative;
    if (!json_number_text(value, &number) || number.len == 0) return false;
    negative = number.ptr[0] == '-';
    if (negative) {
        number.ptr++;
        number.len--;
    }
    if (!unsigned_cents(number, &size) || size > (uint64_t)max_cents) return false;
    *cents = negative ? -(int64_t)size : (int64_t)size;
    return true;
}

bool booktool_printable(core_str_t value) {
    size_t position = 0;
    while (position < value.len) {
        unsigned char byte = (unsigned char)value.ptr[position];
        size_t length = json_utf8_seq_len((const unsigned char *)value.ptr + position, value.len - position);
        if (length == 0 || byte < BYTE_FIRST_PRINTABLE || byte == BYTE_DELETE) return false;
        position += length;
    }
    return true;
}

bool booktool_day_of(const json_value_t *value, int32_t *day) {
    core_str_t date;
    int32_t read = 0;
    if (!json_get_str(value, &date) || !eutime_day_from_text(date, &read)) return false;
    if (read < BANKBOOK_DAY_MIN || read > BANKBOOK_DAY_MAX) return false;
    *day = read;
    return true;
}

booktool_arg_t booktool_arg_day(const json_value_t *args, const char *key, const char *name, int32_t *day,
                                core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, key);
    if (given == NULL) return BOOKTOOL_ARG_ABSENT;
    if (booktool_day_of(given, day)) return BOOKTOOL_ARG_GIVEN;
    booktool_put(text, name);
    booktool_put(text, ": give a date as YYYY-MM-DD between ");
    booktool_put_date(text, BANKBOOK_DAY_MIN);
    booktool_put(text, " and ");
    booktool_put_date(text, BANKBOOK_DAY_MAX);
    booktool_put_line(text, ".");
    return BOOKTOOL_ARG_BAD;
}

booktool_arg_t booktool_arg_month(const json_value_t *args, int32_t *month_first, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "month");
    core_str_t month;
    if (given == NULL) return BOOKTOOL_ARG_ABSENT;
    if (json_get_str(given, &month) && eutime_month_from_text(month, month_first) &&
        *month_first >= BANKBOOK_DAY_MIN && *month_first <= BANKBOOK_DAY_MAX) {
        return BOOKTOOL_ARG_GIVEN;
    }
    booktool_put_line(text, "month: give a month as YYYY-MM.");
    return BOOKTOOL_ARG_BAD;
}

booktool_arg_t booktool_arg_balance(const json_value_t *args, const char *key, const char *name, int64_t *cents,
                                    core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, key);
    if (given == NULL) return BOOKTOOL_ARG_ABSENT;
    if (booktool_cents(given, BANKBOOK_BALANCE_MAX_CENTS, cents)) return BOOKTOOL_ARG_GIVEN;
    booktool_put(text, name);
    booktool_put(text, ": give an amount with at most two decimals, at most ");
    core_buf_put_u64(text, BOOKTOOL_BALANCE_UNITS);
    booktool_put_line(text, " in size.");
    return BOOKTOOL_ARG_BAD;
}
