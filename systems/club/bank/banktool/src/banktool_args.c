#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/bank/banktool/src/banktool_internal.h"

enum {
    WHOLE_DIGITS_MAX = 9,
    EURO_DIGITS_MAX = 9,
    CENT_DIGITS_MAX = 2,
    BYTE_DELETE = 0x7F,
    BYTE_FIRST_PRINTABLE = 0x20
};

bool banktool_args_object(const json_value_t *args, core_buf_t *text) {
    if (args == NULL || json_type(args) == JSON_OBJECT) return true;
    return banktool_fail(text, "arguments: give a JSON object.");
}

static bool name_listed(core_str_t key, const char *const *names, size_t n_names) {
    size_t position;
    for (position = 0; position < n_names; position++) {
        if (core_str_eq(key, core_str_from_cstr(names[position]))) return true;
    }
    return false;
}

bool banktool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text) {
    size_t position;
    for (position = 0; position < json_len(args); position++) {
        core_str_t key = json_key_at(args, position);
        if (name_listed(key, names, n_names)) continue;
        banktool_put(text, "unknown argument: ");
        banktool_put_arg_name(text, key);
        return banktool_fail(text, ".");
    }
    return true;
}

const json_value_t *banktool_arg(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

bool banktool_required(banktool_arg_t got, const char *name, core_buf_t *text) {
    if (got == BANKTOOL_ARG_GIVEN) return true;
    if (got == BANKTOOL_ARG_ABSENT) {
        banktool_put(text, name);
        banktool_put_line(text, ": required.");
    }
    return false;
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

bool banktool_whole_number(const json_value_t *value, uint32_t max, uint32_t *out) {
    core_str_t number;
    uint64_t whole = 0;
    size_t digits;
    if (!json_number_text(value, &number)) return false;
    digits = read_digits(number, 0, WHOLE_DIGITS_MAX + 1u, &whole);
    if (digits == 0 || digits > WHOLE_DIGITS_MAX || digits != number.len || whole > max) return false;
    *out = (uint32_t)whole;
    return true;
}

bool banktool_cents_from_number(core_str_t number, int64_t max_cents, int64_t *cents) {
    uint64_t euros = 0, fraction = 0;
    size_t position = read_digits(number, 0, EURO_DIGITS_MAX + 1u, &euros), decimals = 0;
    if (position == 0 || position > EURO_DIGITS_MAX) return false;
    if (position < number.len && number.ptr[position] == '.') {
        decimals = read_digits(number, position + 1u, CENT_DIGITS_MAX + 1u, &fraction);
        if (decimals == 0 || decimals > CENT_DIGITS_MAX) return false;
        position += 1u + decimals;
    }
    if (position != number.len) return false;
    if (decimals == 1) fraction *= 10u;
    *cents = (int64_t)(euros * BANKTOOL_CENTS_PER_EURO + fraction);
    return *cents <= max_cents;
}

static bool day_from(const json_value_t *value, int32_t *day) {
    core_str_t date;
    int32_t read = 0;
    if (!json_get_str(value, &date) || !eutime_day_from_text(date, &read)) return false;
    if (read < BANKTOOL_FIRST_DAY || read > BANKTOOL_LAST_DAY) return false;
    *day = read;
    return true;
}

banktool_arg_t banktool_arg_date(const json_value_t *args, const char *name, int32_t *day, core_buf_t *text) {
    const json_value_t *given = banktool_arg(args, name);
    if (given == NULL) return BANKTOOL_ARG_ABSENT;
    if (day_from(given, day)) return BANKTOOL_ARG_GIVEN;
    banktool_put(text, name);
    banktool_put(text, ": give a date as YYYY-MM-DD between ");
    banktool_put_date(text, BANKTOOL_FIRST_DAY);
    banktool_put(text, " and ");
    banktool_put_date(text, BANKTOOL_LAST_DAY);
    banktool_put_line(text, ".");
    return BANKTOOL_ARG_BAD;
}

bool banktool_due_window(int32_t day, int32_t today, core_buf_t *text) {
    if (day >= today && day <= today + BANKTOOL_DUE_DAYS_MAX) return true;
    banktool_put(text, "due_date: give a date from today to ");
    banktool_put_date(text, today + BANKTOOL_DUE_DAYS_MAX);
    return banktool_fail(text, ".");
}

bool banktool_paid_window(int32_t day, int32_t today, core_buf_t *text) {
    if (day >= today - BANKTOOL_PAID_DAYS_BACK && day <= today) return true;
    banktool_put(text, "paid_date: give a date from ");
    banktool_put_date(text, today - BANKTOOL_PAID_DAYS_BACK);
    return banktool_fail(text, " to today.");
}

bool banktool_arg_offset(const json_value_t *args, uint32_t max, uint32_t *offset, core_buf_t *text) {
    const json_value_t *given = banktool_arg(args, "offset");
    *offset = 0;
    if (given == NULL || banktool_whole_number(given, max, offset)) return true;
    banktool_put(text, "offset: give a whole number from 0 to ");
    banktool_put_u64(text, max);
    return banktool_fail(text, ".");
}

bool banktool_arg_flag(const json_value_t *args, const char *name, bool *flag, core_buf_t *text) {
    const json_value_t *given = banktool_arg(args, name);
    *flag = false;
    if (given == NULL || json_get_bool(given, flag)) return true;
    banktool_put(text, name);
    return banktool_fail(text, ": give true or false.");
}

bool banktool_printable(core_str_t value) {
    size_t position = 0;
    while (position < value.len) {
        unsigned char byte = (unsigned char)value.ptr[position];
        size_t length = json_utf8_seq_len((const unsigned char *)value.ptr + position, value.len - position);
        if (length == 0 || byte < BYTE_FIRST_PRINTABLE || byte == BYTE_DELETE) return false;
        position += length;
    }
    return true;
}

static bool bad_request_id(core_buf_t *text) {
    banktool_put(text, "request_id: give a whole number from 1 to ");
    banktool_put_u64(text, PAYREQ_CAP);
    return banktool_fail(text, ".");
}

bool banktool_arg_request(const banktool_run_t *run, const json_value_t *args, bool required, uint32_t *request,
                          core_buf_t *text) {
    const json_value_t *given = banktool_arg(args, "request_id");
    *request = 0;
    if (given == NULL) return required ? banktool_fail(text, "request_id: required.") : true;
    if (!banktool_whole_number(given, PAYREQ_CAP, request) || *request == 0) return bad_request_id(text);
    if (payreq_get(run->payreq, *request) != NULL) return true;
    banktool_put(text, "request_id: no request ");
    banktool_put_u64(text, *request);
    return banktool_fail(text, ".");
}
