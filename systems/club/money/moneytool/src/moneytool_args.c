#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/moneytool/src/moneytool_impl.h"

enum { EURO_DIGITS_MAX = 7, CENT_DIGITS_MAX = 2, CENTS_PER_EURO = 100 };

void moneytool_put_line(core_buf_t *text, const char *line) {
    moneytool_put(text, line);
    moneytool_put(text, "\n");
}

bool moneytool_fail(core_buf_t *text, const char *message) {
    moneytool_put_line(text, message);
    return false;
}

bool moneytool_args_object(const json_value_t *args, core_buf_t *text) {
    if (args == NULL || json_type(args) == JSON_OBJECT) return true;
    return moneytool_fail(text, "arguments: give a JSON object.");
}

static bool name_listed(core_str_t key, const char *const *names, size_t n_names) {
    size_t at;
    for (at = 0; at < n_names; at++) {
        if (core_str_eq(key, core_str_from_cstr(names[at]))) return true;
    }
    return false;
}

bool moneytool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text) {
    size_t at;
    for (at = 0; at < json_len(args); at++) {
        core_str_t key = json_key_at(args, at);
        if (name_listed(key, names, n_names)) continue;
        moneytool_put(text, "unknown argument: ");
        moneytool_put_arg_name(text, key);
        return moneytool_fail(text, ".");
    }
    return true;
}

const json_value_t *moneytool_arg(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

bool moneytool_required(moneytool_arg_t got, const char *name, core_buf_t *text) {
    if (got == MONEYTOOL_ARG_GIVEN) return true;
    if (got == MONEYTOOL_ARG_ABSENT) {
        moneytool_put(text, name);
        moneytool_put_line(text, ": required.");
    }
    return false;
}

static moneytool_arg_t bad_night(const char *name, core_buf_t *text) {
    moneytool_put(text, name);
    moneytool_put(text, ": give a night as YYYY-MM-DD between ");
    moneytool_put_date(text, SALES_NIGHT_MIN);
    moneytool_put(text, " and ");
    moneytool_put_date(text, SALES_NIGHT_MAX);
    moneytool_put_line(text, ".");
    return MONEYTOOL_ARG_BAD;
}

moneytool_arg_t moneytool_arg_night(const json_value_t *args, const char *name, int32_t *night, core_buf_t *text) {
    const json_value_t *value = moneytool_arg(args, name);
    core_str_t date;
    int32_t day = 0;
    if (value == NULL) return MONEYTOOL_ARG_ABSENT;
    if (!json_get_str(value, &date) || !eutime_day_from_text(date, &day)) return bad_night(name, text);
    if (!moneytool_night_valid(day)) return bad_night(name, text);
    *night = day;
    return MONEYTOOL_ARG_GIVEN;
}

static moneytool_arg_t bad_cents(const char *name, core_buf_t *text) {
    moneytool_put(text, name);
    moneytool_put(text, ": give euro as a number from 0 to ");
    moneytool_put_u64(text, MONEYTOOL_EURO_MAX);
    moneytool_put_line(text, " with at most two decimals.");
    return MONEYTOOL_ARG_BAD;
}

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static size_t read_digits(core_str_t number, size_t at, int64_t *value) {
    size_t start = at;
    while (at < number.len && is_digit(number.ptr[at]) && at - start <= EURO_DIGITS_MAX) {
        *value = *value * 10 + (number.ptr[at] - '0');
        at++;
    }
    return at - start;
}

static bool cents_from_number(core_str_t number, int64_t *cents) {
    int64_t euros = 0, fraction = 0;
    size_t at = read_digits(number, 0, &euros);
    size_t decimals = 0;
    if (at == 0 || at > EURO_DIGITS_MAX) return false;
    if (at < number.len && number.ptr[at] == '.') {
        decimals = read_digits(number, at + 1u, &fraction);
        if (decimals == 0 || decimals > CENT_DIGITS_MAX) return false;
        at += 1u + decimals;
    }
    if (at != number.len) return false;
    if (decimals == 1) fraction *= 10;
    *cents = euros * CENTS_PER_EURO + fraction;
    return *cents <= (int64_t)MONEYTOOL_EURO_MAX * CENTS_PER_EURO;
}

moneytool_arg_t moneytool_arg_cents(const json_value_t *args, const char *name, int64_t *cents, core_buf_t *text) {
    const json_value_t *value = moneytool_arg(args, name);
    core_str_t number;
    if (value == NULL) return MONEYTOOL_ARG_ABSENT;
    if (!json_number_text(value, &number) || !cents_from_number(number, cents)) return bad_cents(name, text);
    return MONEYTOOL_ARG_GIVEN;
}
