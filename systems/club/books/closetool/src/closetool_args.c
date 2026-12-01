#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/books/closetool/src/closetool_internal.h"

enum {
    WHOLE_DIGITS_MAX = 10,
    UNIT_DIGITS_MAX = 9,
    CENT_DIGITS_MAX = 2,
    BYTE_DELETE = 0x7F,
    BYTE_FIRST_PRINTABLE = 0x20
};

static bool name_listed(core_str_t key, const char *const *names, size_t n_names) {
    size_t position;
    for (position = 0; position < n_names; position++) {
        if (core_str_eq(key, core_str_from_cstr(names[position]))) return true;
    }
    return false;
}

bool closetool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text) {
    size_t position;
    if (args != NULL && json_type(args) != JSON_OBJECT) return closetool_fail(text, "arguments: give a JSON object.");
    for (position = 0; position < json_len(args); position++) {
        core_str_t key = json_key_at(args, position);
        if (name_listed(key, names, n_names)) continue;
        closetool_put(text, "unknown argument: ");
        closetool_put_arg_name(text, key);
        return closetool_fail(text, ".");
    }
    return true;
}

const json_value_t *closetool_arg(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

bool closetool_required(const char *name, core_buf_t *text) {
    closetool_put(text, name);
    return closetool_fail(text, ": required.");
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

bool closetool_whole(const json_value_t *value, uint64_t min, uint64_t max, uint64_t *out) {
    core_str_t number;
    uint64_t whole = 0;
    size_t digits;
    if (!json_number_text(value, &number)) return false;
    digits = read_digits(number, 0, WHOLE_DIGITS_MAX + 1u, &whole);
    if (digits == 0 || digits > WHOLE_DIGITS_MAX || digits != number.len || whole < min || whole > max) return false;
    *out = whole;
    return true;
}

void closetool_put_bad_whole(core_buf_t *text, const char *name, uint64_t min, uint64_t max) {
    closetool_put(text, name);
    closetool_put(text, ": give a whole number from ");
    core_buf_put_u64(text, min);
    closetool_put(text, " to ");
    core_buf_put_u64(text, max);
    closetool_put_line(text, ".");
}

closetool_arg_t closetool_arg_whole(const json_value_t *args, const char *name, uint64_t max, uint64_t *out,
                                    core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, name);
    if (given == NULL) return CLOSETOOL_ARG_ABSENT;
    if (closetool_whole(given, 0, max, out)) return CLOSETOOL_ARG_GIVEN;
    closetool_put_bad_whole(text, name, 0, max);
    return CLOSETOOL_ARG_BAD;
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
    *cents = units * CLOSETOOL_CENTS_PER_UNIT + fraction;
    return true;
}

bool closetool_cents(const json_value_t *value, int64_t max_cents, int64_t *cents) {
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

bool closetool_text_ok(core_str_t value) {
    size_t position = 0;
    while (position < value.len) {
        unsigned char byte = (unsigned char)value.ptr[position];
        size_t length = json_utf8_seq_len((const unsigned char *)value.ptr + position, value.len - position);
        if (length == 0 || byte < BYTE_FIRST_PRINTABLE || byte == BYTE_DELETE) return false;
        position += length;
    }
    return true;
}

closetool_arg_t closetool_arg_note(const json_value_t *args, const char *name, size_t max, core_str_t *note,
                                   core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, name);
    if (given == NULL) return CLOSETOOL_ARG_ABSENT;
    if (json_get_str(given, note) && note->len >= 1 && note->len <= max && closetool_text_ok(*note)) {
        return CLOSETOOL_ARG_GIVEN;
    }
    closetool_put(text, name);
    closetool_put(text, ": give 1 to ");
    core_buf_put_u64(text, max);
    closetool_put_line(text, " bytes of text without line breaks.");
    return CLOSETOOL_ARG_BAD;
}

closetool_arg_t closetool_arg_day(const json_value_t *args, const char *name, bool empty_ok, int32_t *day,
                                  core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, name);
    core_str_t date;
    int32_t read = 0;
    if (given == NULL) return CLOSETOOL_ARG_ABSENT;
    *day = 0;
    if (json_get_str(given, &date) && empty_ok && date.len == 0) return CLOSETOOL_ARG_GIVEN;
    if (json_get_str(given, &date) && eutime_day_from_text(date, &read) && read >= FISCAL_DAY_MIN &&
        read <= FISCAL_DAY_MAX) {
        *day = read;
        return CLOSETOOL_ARG_GIVEN;
    }
    closetool_put(text, name);
    closetool_put(text, ": give a date as YYYY-MM-DD between ");
    closetool_put_date(text, FISCAL_DAY_MIN);
    closetool_put(text, " and ");
    closetool_put_date(text, FISCAL_DAY_MAX);
    closetool_put_line(text, ".");
    return CLOSETOOL_ARG_BAD;
}

closetool_arg_t closetool_arg_month(const closetool_run_t *run, const json_value_t *args, int32_t *month_first,
                                    core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, "month");
    core_str_t month;
    if (given == NULL) return CLOSETOOL_ARG_ABSENT;
    if (!json_get_str(given, &month) || !eutime_month_from_text(month, month_first) ||
        *month_first < MONTHEND_DAY_MIN || *month_first > MONTHEND_DAY_MAX) {
        closetool_put_line(text, "month: give a month as YYYY-MM.");
        return CLOSETOOL_ARG_BAD;
    }
    if (*month_first > run->this_month) {
        closetool_put_line(text, "month: give a month that has started.");
        return CLOSETOOL_ARG_BAD;
    }
    return CLOSETOOL_ARG_GIVEN;
}

int32_t closetool_previous_month(const closetool_run_t *run) {
    return eutime_month_first(run->this_month - 1);
}

bool closetool_month_needed(const closetool_run_t *run, const json_value_t *args, bool required, int32_t *month,
                            core_buf_t *text) {
    closetool_arg_t given = closetool_arg_month(run, args, month, text);
    if (given == CLOSETOOL_ARG_BAD) return false;
    if (given == CLOSETOOL_ARG_GIVEN) return true;
    if (required) return closetool_required("month", text);
    *month = closetool_previous_month(run);
    return true;
}

closetool_arg_t closetool_arg_bool(const json_value_t *args, const char *name, bool *value, core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, name);
    if (given == NULL) return CLOSETOOL_ARG_ABSENT;
    if (json_get_bool(given, value)) return CLOSETOOL_ARG_GIVEN;
    closetool_put(text, name);
    closetool_put_line(text, ": give true or false.");
    return CLOSETOOL_ARG_BAD;
}

closetool_arg_t closetool_arg_word(const json_value_t *args, const char *name, const char *const *words,
                                   size_t n_words, uint8_t *choice) {
    const json_value_t *given = closetool_arg(args, name);
    core_str_t word;
    size_t position;
    if (given == NULL) return CLOSETOOL_ARG_ABSENT;
    if (!json_get_str(given, &word)) return CLOSETOOL_ARG_BAD;
    for (position = 0; position < n_words; position++) {
        if (core_str_eq(word, core_str_from_cstr(words[position]))) {
            *choice = (uint8_t)position;
            return CLOSETOOL_ARG_GIVEN;
        }
    }
    return CLOSETOOL_ARG_BAD;
}

bool closetool_arg_offset(const json_value_t *args, size_t *offset, core_buf_t *text) {
    uint64_t value = 0;
    *offset = 0;
    if (closetool_arg_whole(args, "offset", CLOSETOOL_OFFSET_MAX, &value, text) == CLOSETOOL_ARG_BAD) return false;
    *offset = (size_t)value;
    return true;
}
