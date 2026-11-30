#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/invoices/invtool/src/invtool_internal.h"

enum {
    WHOLE_DIGITS_MAX = 19,
    UNIT_DIGITS_MAX = 12,
    DECIMALS_MAX = 2,
    CENTS_PER_UNIT = 100,
    BYTE_DELETE = 0x7F,
    BYTE_FIRST_PRINTABLE = 0x20
};

bool invtool_args_object(const json_value_t *args, core_buf_t *text) {
    if (args == NULL || json_type(args) == JSON_OBJECT) return true;
    return invtool_fail(text, "arguments: give a JSON object.");
}

static bool name_listed(core_str_t key, const char *const *names, size_t n_names) {
    size_t position;
    for (position = 0; position < n_names; position++) {
        if (core_str_eq(key, core_str_from_cstr(names[position]))) return true;
    }
    return false;
}

bool invtool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text) {
    size_t position;
    for (position = 0; position < json_len(args); position++) {
        core_str_t key = json_key_at(args, position);
        if (name_listed(key, names, n_names)) continue;
        invtool_put(text, "unknown argument: ");
        invtool_put_arg_name(text, key);
        return invtool_fail(text, ".");
    }
    return true;
}

const json_value_t *invtool_arg(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

static bool digits_value(core_str_t number, size_t *position, size_t limit, uint64_t *value, size_t *count) {
    while (*position < number.len && number.ptr[*position] >= '0' && number.ptr[*position] <= '9') {
        if (*count >= limit) return false;
        *value = *value * 10u + (uint64_t)(number.ptr[*position] - '0');
        (*count)++;
        (*position)++;
    }
    return true;
}

bool invtool_whole(const json_value_t *value, uint64_t max, uint64_t *out) {
    core_str_t number;
    uint64_t whole = 0;
    size_t position = 0, count = 0;
    if (!json_number_text(value, &number)) return false;
    if (!digits_value(number, &position, WHOLE_DIGITS_MAX, &whole, &count) || count == 0) return false;
    if (position != number.len) return false;
    if (whole > max) return false;
    *out = whole;
    return true;
}

bool invtool_cents_of(const json_value_t *value, int32_t *cents) {
    core_str_t number;
    uint64_t units = 0, fraction = 0, total;
    size_t position = 0, digits = 0, decimals = 0;
    bool negative;
    if (!json_number_text(value, &number) || number.len == 0) return false;
    negative = number.ptr[0] == '-';
    position = negative ? 1u : 0u;
    if (!digits_value(number, &position, UNIT_DIGITS_MAX, &units, &digits) || digits == 0) return false;
    if (position < number.len && number.ptr[position] == '.') {
        position++;
        if (!digits_value(number, &position, DECIMALS_MAX, &fraction, &decimals) || decimals == 0) return false;
        if (decimals == 1) fraction *= 10u;
    }
    total = units * CENTS_PER_UNIT + fraction;
    if (position != number.len || total > INVOICES_AMOUNT_MAX_CENTS) return false;
    *cents = negative ? -(int32_t)total : (int32_t)total;
    return true;
}

bool invtool_text_ok(core_str_t value) {
    size_t position = 0;
    while (position < value.len) {
        unsigned char byte = (unsigned char)value.ptr[position];
        size_t length = json_utf8_seq_len((const unsigned char *)value.ptr + position, value.len - position);
        if (length == 0 || byte < BYTE_FIRST_PRINTABLE || byte == BYTE_DELETE) return false;
        position += length;
    }
    return true;
}

bool invtool_required(const json_value_t *args, const char *name, core_buf_t *text) {
    if (invtool_arg(args, name) != NULL) return true;
    invtool_put(text, name);
    return invtool_fail(text, ": required.");
}

invtool_arg_t invtool_arg_invoice(const invtool_ctx_t *ctx, const json_value_t *args, uint32_t *invoice,
                                  core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, "invoice_id");
    uint64_t number = 0;
    *invoice = 0;
    if (given == NULL) return INVTOOL_ARG_ABSENT;
    if (!invtool_whole(given, INVOICES_CAP, &number) || number == 0) {
        invtool_put(text, "invoice_id: give a whole number from 1 to ");
        invtool_put_u64(text, INVOICES_CAP);
        invtool_put_line(text, ".");
        return INVTOOL_ARG_BAD;
    }
    *invoice = (uint32_t)number;
    if (ctx == NULL || invoices_exists(ctx->invoices, *invoice)) return INVTOOL_ARG_GIVEN;
    invtool_put(text, "invoice_id: no invoice ");
    invtool_put_u64(text, number);
    invtool_put_line(text, ".");
    return INVTOOL_ARG_BAD;
}

invtool_arg_t invtool_arg_text(const json_value_t *args, const char *name, size_t max, core_str_t *out,
                               core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, name);
    *out = (core_str_t){NULL, 0};
    if (given == NULL) return INVTOOL_ARG_ABSENT;
    if (json_get_str(given, out) && out->len > 0 && out->len <= max && invtool_text_ok(*out)) return INVTOOL_ARG_GIVEN;
    invtool_put(text, name);
    invtool_put(text, ": give 1 to ");
    invtool_put_u64(text, max);
    invtool_put_line(text, " bytes of text without line breaks.");
    return INVTOOL_ARG_BAD;
}

invtool_arg_t invtool_arg_offset(const json_value_t *args, uint32_t *offset, core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, "offset");
    uint64_t number = 0;
    *offset = 0;
    if (given == NULL) return INVTOOL_ARG_ABSENT;
    if (invtool_whole(given, INVOICES_CAP, &number)) {
        *offset = (uint32_t)number;
        return INVTOOL_ARG_GIVEN;
    }
    invtool_put(text, "offset: give a whole number from 0 to ");
    invtool_put_u64(text, INVOICES_CAP);
    invtool_put_line(text, ".");
    return INVTOOL_ARG_BAD;
}

bool invtool_bad_date(core_buf_t *text, core_str_t name) {
    invtool_put_str(text, name);
    invtool_put(text, ": give a date as YYYY-MM-DD between ");
    invtool_put_date(text, INVTOOL_FIRST_DAY);
    invtool_put(text, " and ");
    invtool_put_date(text, INVTOOL_LAST_DAY);
    return invtool_fail(text, ".");
}

bool invtool_day_of(const json_value_t *value, bool clear_allowed, int32_t *day) {
    core_str_t date;
    int32_t read = 0;
    if (!json_get_str(value, &date)) return false;
    if (date.len == 0 && clear_allowed) {
        *day = 0;
        return true;
    }
    if (!eutime_day_from_text(date, &read) || read < INVTOOL_FIRST_DAY || read > INVTOOL_LAST_DAY) return false;
    *day = read;
    return true;
}
