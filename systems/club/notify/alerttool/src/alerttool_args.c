#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/notify/alerttool/src/alerttool_internal.h"

enum { WHOLE_DIGITS_MAX = 9, BYTE_DELETE = 0x7F, BYTE_FIRST_PRINTABLE = 0x20 };

bool alerttool_args_object(const json_value_t *args, core_buf_t *text) {
    if (args == NULL || json_type(args) == JSON_OBJECT) return true;
    return alerttool_fail(text, "arguments: give a JSON object.");
}

static bool name_listed(core_str_t key, const char *const *names, size_t n_names) {
    size_t at;
    for (at = 0; at < n_names; at++) {
        if (core_str_eq(key, core_str_from_cstr(names[at]))) return true;
    }
    return false;
}

bool alerttool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text) {
    size_t at;
    for (at = 0; at < json_len(args); at++) {
        core_str_t key = json_key_at(args, at);
        if (name_listed(key, names, n_names)) continue;
        alerttool_put(text, "unknown argument: ");
        alerttool_put_arg_name(text, key);
        return alerttool_fail(text, ".");
    }
    return true;
}

const json_value_t *alerttool_arg(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

bool alerttool_whole_number(const json_value_t *value, uint32_t max, uint32_t *out) {
    core_str_t number;
    uint64_t whole = 0;
    size_t at;
    if (!json_number_text(value, &number) || number.len == 0 || number.len > WHOLE_DIGITS_MAX) return false;
    for (at = 0; at < number.len; at++) {
        if (number.ptr[at] < '0' || number.ptr[at] > '9') return false;
        whole = whole * 10u + (uint64_t)(number.ptr[at] - '0');
    }
    if (whole > max) return false;
    *out = (uint32_t)whole;
    return true;
}

static bool day_from(const json_value_t *value, int32_t *day) {
    core_str_t date;
    int32_t read = 0;
    if (!json_get_str(value, &date) || !eutime_day_from_text(date, &read)) return false;
    if (read < ALERTTOOL_FIRST_DATE_DAY || read > ALERTTOOL_LAST_DATE_DAY) return false;
    *day = read;
    return true;
}

alerttool_arg_t alerttool_arg_date(const json_value_t *args, const char *name, int32_t *day, core_buf_t *text) {
    const json_value_t *given = alerttool_arg(args, name);
    if (given == NULL) return ALERTTOOL_ARG_ABSENT;
    if (day_from(given, day)) return ALERTTOOL_ARG_GIVEN;
    alerttool_put(text, name);
    alerttool_put(text, ": give a date as YYYY-MM-DD between ");
    alerttool_put_date(text, ALERTTOOL_FIRST_DATE_DAY);
    alerttool_put(text, " and ");
    alerttool_put_date(text, ALERTTOOL_LAST_DATE_DAY);
    alerttool_put_line(text, ".");
    return ALERTTOOL_ARG_BAD;
}

static bool printable_utf8(core_str_t value) {
    size_t at = 0;
    while (at < value.len) {
        unsigned char byte = (unsigned char)value.ptr[at];
        size_t length = json_utf8_seq_len((const unsigned char *)value.ptr + at, value.len - at);
        if (length == 0 || byte < BYTE_FIRST_PRINTABLE || byte == BYTE_DELETE) return false;
        at += length;
    }
    return true;
}

alerttool_arg_t alerttool_arg_note(const json_value_t *args, core_str_t *note, core_buf_t *text) {
    const json_value_t *given = alerttool_arg(args, "note");
    *note = (core_str_t){NULL, 0};
    if (given == NULL) return ALERTTOOL_ARG_ABSENT;
    if (json_get_str(given, note) && note->len > 0 && note->len <= NOTIFY_NOTE_MAX && printable_utf8(*note)) {
        return ALERTTOOL_ARG_GIVEN;
    }
    alerttool_put(text, "note: give 1 to ");
    alerttool_put_u64(text, NOTIFY_NOTE_MAX);
    alerttool_put_line(text, " bytes of text without line breaks.");
    return ALERTTOOL_ARG_BAD;
}
