#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_internal.h"

enum { WHOLE_DIGITS_MAX = 9 };

static bool name_listed(core_str_t key, const char *const *names, size_t n_names) {
    size_t position;
    for (position = 0; position < n_names; position++) {
        if (core_str_eq(key, core_str_from_cstr(names[position]))) return true;
    }
    return false;
}

bool labourtool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text) {
    size_t position;
    if (args != NULL && json_type(args) != JSON_OBJECT) return labourtool_fail(text, "arguments: give a JSON object.");
    for (position = 0; position < json_len(args); position++) {
        core_str_t key = json_key_at(args, position);
        if (name_listed(key, names, n_names)) continue;
        labourtool_put(text, "unknown argument: ");
        labourtool_put_arg_name(text, key);
        return labourtool_fail(text, ".");
    }
    return true;
}

const json_value_t *labourtool_arg(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

bool labourtool_required(const char *name, core_buf_t *text) {
    labourtool_put(text, name);
    return labourtool_fail(text, ": required.");
}

bool labourtool_whole_number(const json_value_t *value, uint32_t min, uint32_t max, uint32_t *out) {
    core_str_t number;
    uint64_t whole = 0;
    size_t position;
    if (!json_number_text(value, &number) || number.len == 0 || number.len > WHOLE_DIGITS_MAX) return false;
    for (position = 0; position < number.len; position++) {
        char digit = number.ptr[position];
        if (digit < '0' || digit > '9') return false;
        whole = whole * 10u + (uint64_t)(digit - '0');
    }
    if (whole < min || whole > max) return false;
    *out = (uint32_t)whole;
    return true;
}

void labourtool_put_bad_whole(core_buf_t *text, const char *name, uint32_t min, uint32_t max) {
    labourtool_put(text, name);
    labourtool_put(text, ": give a whole number from ");
    core_buf_put_u64(text, min);
    labourtool_put(text, " to ");
    core_buf_put_u64(text, max);
    labourtool_put_line(text, ".");
}

bool labourtool_day_of(const json_value_t *value, int32_t *day) {
    core_str_t date;
    int32_t read = 0;
    if (!json_get_str(value, &date) || !eutime_day_from_text(date, &read)) return false;
    if (read < CONTRACTS_DAY_MIN || read > CONTRACTS_DAY_MAX) return false;
    *day = read;
    return true;
}

labourtool_arg_t labourtool_arg_day(const json_value_t *args, const char *name, int32_t *day, core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, name);
    if (given == NULL) return LABOURTOOL_ARG_ABSENT;
    if (labourtool_day_of(given, day)) return LABOURTOOL_ARG_GIVEN;
    labourtool_put(text, name);
    labourtool_put(text, ": give a date as YYYY-MM-DD between ");
    labourtool_put_date(text, CONTRACTS_DAY_MIN);
    labourtool_put(text, " and ");
    labourtool_put_date(text, CONTRACTS_DAY_MAX);
    labourtool_put_line(text, ".");
    return LABOURTOOL_ARG_BAD;
}

labourtool_arg_t labourtool_arg_month(const json_value_t *args, const char *name, int32_t *month_first,
                                      core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, name);
    core_str_t month;
    if (given == NULL) return LABOURTOOL_ARG_ABSENT;
    if (json_get_str(given, &month) && eutime_month_from_text(month, month_first) &&
        *month_first >= CONTRACTS_DAY_MIN && *month_first <= CONTRACTS_DAY_MAX) {
        return LABOURTOOL_ARG_GIVEN;
    }
    labourtool_put(text, name);
    labourtool_put_line(text, ": give a month as YYYY-MM.");
    return LABOURTOOL_ARG_BAD;
}

static bool holds_at(core_str_t value) {
    return value.len > 0 && memchr(value.ptr, '@', value.len) != NULL;
}

static uint32_t person_of(const labourtool_run_t *run, const json_value_t *given) {
    uint64_t number = 0;
    core_str_t email;
    if (json_get_u64(given, &number)) {
        if (number == 0 || number > UINT32_MAX) return 0;
        return people_exists(run->people, (uint32_t)number) ? (uint32_t)number : 0;
    }
    if (json_get_str(given, &email) && holds_at(email)) return people_by_email(run->people, email);
    return 0;
}

labourtool_arg_t labourtool_arg_person(const labourtool_run_t *run, const json_value_t *args, uint32_t *person,
                                       core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, "person");
    if (given == NULL) return LABOURTOOL_ARG_ABSENT;
    *person = person_of(run, given);
    if (*person != 0) return LABOURTOOL_ARG_GIVEN;
    labourtool_put_line(text, "person: give a person id or email from people.");
    return LABOURTOOL_ARG_BAD;
}

labourtool_arg_t labourtool_arg_position(const labourtool_run_t *run, const json_value_t *args, uint8_t *position,
                                         core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, "position");
    core_str_t name;
    if (given == NULL) return LABOURTOOL_ARG_ABSENT;
    *position = 0;
    if (json_get_str(given, &name) && name.len > 0) *position = shifts_position_by_name(run->shifts, name);
    if (*position != 0) return LABOURTOOL_ARG_GIVEN;
    labourtool_put_line(text, "position: give a position name from shifts list_positions.");
    return LABOURTOOL_ARG_BAD;
}

labourtool_arg_t labourtool_arg_bool(const json_value_t *args, const char *name, bool *value, core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, name);
    if (given == NULL) return LABOURTOOL_ARG_ABSENT;
    if (json_get_bool(given, value)) return LABOURTOOL_ARG_GIVEN;
    labourtool_put(text, name);
    labourtool_put_line(text, ": give true or false.");
    return LABOURTOOL_ARG_BAD;
}

bool labourtool_arg_offset(const json_value_t *args, size_t *offset, core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, "offset");
    uint32_t value = 0;
    *offset = 0;
    if (given == NULL) return true;
    if (!labourtool_whole_number(given, 0, LABOURTOOL_OFFSET_MAX, &value)) {
        labourtool_put_bad_whole(text, "offset", 0, LABOURTOOL_OFFSET_MAX);
        return false;
    }
    *offset = value;
    return true;
}

labourtool_arg_t labourtool_arg_choice(const json_value_t *args, const char *name, const char *const *words,
                                       size_t n_words, uint8_t *choice) {
    const json_value_t *given = labourtool_arg(args, name);
    core_str_t word;
    size_t position;
    if (given == NULL) return LABOURTOOL_ARG_ABSENT;
    if (!json_get_str(given, &word)) return LABOURTOOL_ARG_BAD;
    for (position = 0; position < n_words; position++) {
        if (core_str_eq(word, core_str_from_cstr(words[position]))) {
            *choice = (uint8_t)position;
            return LABOURTOOL_ARG_GIVEN;
        }
    }
    return LABOURTOOL_ARG_BAD;
}
