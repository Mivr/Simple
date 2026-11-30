#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

enum { CENT_DIGITS_MAX = 2, WHOLE_DIGITS_MAX = 9, BYTE_DELETE = 0x7F, BYTE_FIRST_PRINTABLE = 0x20 };

bool ledgertool_args_object(const json_value_t *args, core_buf_t *text) {
    if (args == NULL || json_type(args) == JSON_OBJECT) return true;
    return ledgertool_fail(text, "arguments: give a JSON object.");
}

static bool name_listed(core_str_t key, const char *const *names, size_t n_names) {
    size_t at;
    for (at = 0; at < n_names; at++) {
        if (core_str_eq(key, core_str_from_cstr(names[at]))) return true;
    }
    return false;
}

bool ledgertool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text) {
    size_t at;
    for (at = 0; at < json_len(args); at++) {
        core_str_t key = json_key_at(args, at);
        if (name_listed(key, names, n_names)) continue;
        ledgertool_put(text, "unknown argument: ");
        ledgertool_put_arg_name(text, key);
        return ledgertool_fail(text, ".");
    }
    return true;
}

const json_value_t *ledgertool_arg(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

bool ledgertool_required(ledgertool_arg_t got, const char *name, core_buf_t *text) {
    if (got == LEDGERTOOL_ARG_GIVEN) return true;
    if (got == LEDGERTOOL_ARG_ABSENT) {
        ledgertool_put(text, name);
        ledgertool_put_line(text, ": required.");
    }
    return false;
}

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static size_t read_digits(core_str_t number, size_t at, size_t most, uint64_t *value) {
    size_t start = at;
    while (at < number.len && is_digit(number.ptr[at]) && at - start < most) {
        *value = *value * 10u + (uint64_t)(number.ptr[at] - '0');
        at++;
    }
    return at - start;
}

bool ledgertool_whole_number(const json_value_t *value, uint32_t max, uint32_t *out) {
    core_str_t number;
    uint64_t whole = 0;
    size_t digits;
    if (!json_number_text(value, &number)) return false;
    digits = read_digits(number, 0, WHOLE_DIGITS_MAX, &whole);
    if (digits == 0 || digits != number.len || whole > max) return false;
    *out = (uint32_t)whole;
    return true;
}

static bool cents_from_number(core_str_t number, int64_t max_cents, int64_t *cents) {
    uint64_t euros = 0, fraction = 0;
    size_t at = read_digits(number, 0, LEDGERTOOL_EURO_DIGITS_MAX + 1u, &euros);
    size_t decimals = 0;
    if (at == 0 || at > LEDGERTOOL_EURO_DIGITS_MAX) return false;
    if (at < number.len && number.ptr[at] == '.') {
        decimals = read_digits(number, at + 1u, CENT_DIGITS_MAX + 1u, &fraction);
        if (decimals == 0 || decimals > CENT_DIGITS_MAX) return false;
        at += 1u + decimals;
    }
    if (at != number.len) return false;
    if (decimals == 1) fraction *= 10u;
    *cents = (int64_t)(euros * LEDGERTOOL_CENTS_PER_EURO + fraction);
    return *cents <= max_cents;
}

ledgertool_arg_t ledgertool_arg_euro(const json_value_t *args, const char *name, int64_t max_cents, int64_t *cents) {
    const json_value_t *value = ledgertool_arg(args, name);
    core_str_t number;
    if (value == NULL) return LEDGERTOOL_ARG_ABSENT;
    if (!json_number_text(value, &number) || !cents_from_number(number, max_cents, cents)) return LEDGERTOOL_ARG_BAD;
    return LEDGERTOOL_ARG_GIVEN;
}

ledgertool_arg_t ledgertool_arg_count_euro(const json_value_t *args, const char *name, int64_t *cents,
                                           core_buf_t *text) {
    ledgertool_arg_t got = ledgertool_arg_euro(args, name, LEDGER_COUNT_MAX_CENTS, cents);
    if (got != LEDGERTOOL_ARG_BAD) return got;
    ledgertool_put(text, name);
    ledgertool_put(text, ": give euro as a number from 0 to ");
    ledgertool_put_u64(text, LEDGER_COUNT_MAX_CENTS / LEDGERTOOL_CENTS_PER_EURO);
    ledgertool_put_line(text, " with at most two decimals.");
    return LEDGERTOOL_ARG_BAD;
}

static bool text_bytes_ok(core_str_t value) {
    size_t at;
    for (at = 0; at < value.len; at++) {
        unsigned char byte = (unsigned char)value.ptr[at];
        if (byte < BYTE_FIRST_PRINTABLE || byte == BYTE_DELETE) return false;
    }
    return true;
}

ledgertool_arg_t ledgertool_arg_text(const json_value_t *args, const char *name, size_t min_bytes, size_t max_bytes,
                                     core_str_t *value) {
    const json_value_t *given = ledgertool_arg(args, name);
    if (given == NULL) return LEDGERTOOL_ARG_ABSENT;
    if (!json_get_str(given, value) || value->len < min_bytes || value->len > max_bytes) return LEDGERTOOL_ARG_BAD;
    return text_bytes_ok(*value) ? LEDGERTOOL_ARG_GIVEN : LEDGERTOOL_ARG_BAD;
}

ledgertool_arg_t ledgertool_arg_bool(const json_value_t *args, const char *name, bool *value, core_buf_t *text) {
    const json_value_t *given = ledgertool_arg(args, name);
    if (given == NULL) return LEDGERTOOL_ARG_ABSENT;
    if (json_get_bool(given, value)) return LEDGERTOOL_ARG_GIVEN;
    ledgertool_put(text, name);
    ledgertool_put_line(text, ": give true or false.");
    return LEDGERTOOL_ARG_BAD;
}

ledgertool_arg_t ledgertool_arg_offset(const json_value_t *args, uint32_t max, uint32_t *offset, core_buf_t *text) {
    const json_value_t *given = ledgertool_arg(args, "offset");
    if (given == NULL) return LEDGERTOOL_ARG_ABSENT;
    if (ledgertool_whole_number(given, max, offset)) return LEDGERTOOL_ARG_GIVEN;
    ledgertool_put(text, "offset: give a whole number from 0 to ");
    ledgertool_put_u64(text, max);
    ledgertool_put_line(text, ".");
    return LEDGERTOOL_ARG_BAD;
}

static ledgertool_arg_t bad_entry_id(const char *name, core_buf_t *text) {
    ledgertool_put(text, name);
    ledgertool_put(text, ": give a whole number from 1 to ");
    ledgertool_put_u64(text, LEDGER_ENTRIES_CAP);
    ledgertool_put_line(text, ".");
    return LEDGERTOOL_ARG_BAD;
}

ledgertool_arg_t ledgertool_arg_entry_id(const ledgertool_ctx_t *ctx, const json_value_t *args, const char *name,
                                         uint32_t *entry, core_buf_t *text) {
    const json_value_t *given = ledgertool_arg(args, name);
    if (given == NULL) return LEDGERTOOL_ARG_ABSENT;
    if (!ledgertool_whole_number(given, LEDGER_ENTRIES_CAP, entry) || *entry == 0) return bad_entry_id(name, text);
    if (ledger_entry(ctx->ledger, *entry) != NULL) return LEDGERTOOL_ARG_GIVEN;
    ledgertool_put(text, name);
    ledgertool_put(text, ": no entry ");
    ledgertool_put_u64(text, *entry);
    ledgertool_put_line(text, " in the cash ledger.");
    return LEDGERTOOL_ARG_BAD;
}

static bool night_from(const json_value_t *value, int32_t *night) {
    core_str_t date;
    int32_t day = 0;
    if (!json_get_str(value, &date) || !eutime_day_from_text(date, &day)) return false;
    if (day < LEDGER_NIGHT_MIN || day > LEDGER_NIGHT_MAX) return false;
    *night = day;
    return true;
}

ledgertool_arg_t ledgertool_arg_listing_night(const json_value_t *args, const char *name, int32_t *night,
                                              core_buf_t *text) {
    const json_value_t *given = ledgertool_arg(args, name);
    if (given == NULL) return LEDGERTOOL_ARG_ABSENT;
    if (night_from(given, night)) return LEDGERTOOL_ARG_GIVEN;
    ledgertool_put(text, name);
    ledgertool_put(text, ": give a night as YYYY-MM-DD between ");
    ledgertool_put_date(text, LEDGER_NIGHT_MIN);
    ledgertool_put(text, " and ");
    ledgertool_put_date(text, LEDGER_NIGHT_MAX);
    ledgertool_put_line(text, ".");
    return LEDGERTOOL_ARG_BAD;
}

static void put_bad_write_night(core_buf_t *text, const ledgertool_ctx_t *ctx) {
    ledgertool_put(text, "date: give a night as YYYY-MM-DD between ");
    ledgertool_put_date(text, LEDGER_NIGHT_MIN);
    ledgertool_put(text, " and the current night, ");
    ledgertool_put_date(text, ledgertool_current_night(ctx));
    ledgertool_put_line(text, ".");
}

bool ledgertool_write_night_ok(const ledgertool_ctx_t *ctx, int32_t night, core_buf_t *text) {
    if (night >= LEDGER_NIGHT_MIN && night <= LEDGER_NIGHT_MAX && night <= ledgertool_current_night(ctx)) return true;
    put_bad_write_night(text, ctx);
    return false;
}

ledgertool_arg_t ledgertool_arg_write_night(const ledgertool_ctx_t *ctx, const json_value_t *args, int32_t *night,
                                            core_buf_t *text) {
    const json_value_t *given = ledgertool_arg(args, "date");
    if (given == NULL) return LEDGERTOOL_ARG_ABSENT;
    if (night_from(given, night)) return LEDGERTOOL_ARG_GIVEN;
    put_bad_write_night(text, ctx);
    return LEDGERTOOL_ARG_BAD;
}
