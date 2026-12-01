#include "systems/club/staff/labourtool/src/labourtool_contract_args.h"

enum {
    HUNDREDTHS = 100,
    QUARTER_HUNDREDTHS = 25,
    DAILY_MIN_HUNDREDTHS = 100,
    DAILY_MAX_HUNDREDTHS = 800,
    FRACTION_DIGITS_MAX = 2
};

static const char *const contract_names[] = {"contract",     "person",         "kind",          "daily_hours",
                                             "start_date",   "end_date",       "reference_months", "period_start",
                                             "break_minutes", "register_date", "medical_date",  "night_worker",
                                             "position"};
static const char *const kind_words[] = {"part_time", "full_time", "owner", "civil"};

static bool read_contract(const labourtool_run_t *run, const json_value_t *args, labourtool_contract_args_t *out,
                          core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, "contract");
    uint32_t number = 0;
    if (given == NULL) return true;
    if (!labourtool_whole_number(given, 1, LABOURTOOL_CONTRACT_MAX, &number)) {
        labourtool_put_bad_whole(text, "contract", 1, LABOURTOOL_CONTRACT_MAX);
        return false;
    }
    if (contracts_get(run->contracts, (uint16_t)number) == NULL) {
        labourtool_put(text, "contract: no contract ");
        core_buf_put_u64(text, number);
        return labourtool_fail(text, ".");
    }
    out->values.contract = (uint16_t)number;
    out->given |= LABOURTOOL_GIVEN_CONTRACT;
    return true;
}

static bool read_kind(const json_value_t *args, labourtool_contract_args_t *out, core_buf_t *text) {
    uint8_t word = 0;
    labourtool_arg_t given = labourtool_arg_choice(args, "kind", kind_words, sizeof kind_words / sizeof kind_words[0],
                                                   &word);
    if (given == LABOURTOOL_ARG_BAD) return labourtool_fail(text, "kind: give part_time, full_time, owner or civil.");
    if (given == LABOURTOOL_ARG_ABSENT) return true;
    out->values.kind = (uint8_t)(word + CONTRACTS_PART_TIME);
    out->given |= LABOURTOOL_GIVEN_KIND;
    return true;
}

static bool digits_into(core_str_t number, size_t from, size_t to, uint32_t *value) {
    size_t position;
    if (from >= to) return false;
    for (position = from; position < to; position++) {
        char digit = number.ptr[position];
        if (digit < '0' || digit > '9') return false;
        *value = *value * 10u + (uint32_t)(digit - '0');
    }
    return true;
}

static bool hundredths_of(core_str_t number, uint32_t *hundredths) {
    uint32_t whole = 0, fraction = 0;
    size_t point = 0, decimals;
    while (point < number.len && number.ptr[point] != '.') point++;
    if (point == 0 || point > 1u || !digits_into(number, 0, point, &whole)) return false;
    decimals = point < number.len ? number.len - point - 1u : 0;
    if (decimals > FRACTION_DIGITS_MAX) return false;
    if (point < number.len && !digits_into(number, point + 1u, number.len, &fraction)) return false;
    if (decimals == 1) fraction *= 10u;
    *hundredths = whole * HUNDREDTHS + fraction;
    return true;
}

static bool read_daily(const json_value_t *args, labourtool_contract_args_t *out, core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, "daily_hours");
    core_str_t number;
    uint32_t hundredths = 0;
    if (given == NULL) return true;
    if (!json_number_text(given, &number) || !hundredths_of(number, &hundredths) ||
        hundredths < DAILY_MIN_HUNDREDTHS || hundredths > DAILY_MAX_HUNDREDTHS ||
        hundredths % QUARTER_HUNDREDTHS != 0) {
        return labourtool_fail(text, "daily_hours: give hours from 1 to 8 in quarter hours.");
    }
    out->values.daily_minutes = (uint16_t)(hundredths * LABOURTOOL_MINUTE_S / HUNDREDTHS);
    out->given |= LABOURTOOL_GIVEN_DAILY;
    return true;
}

static bool read_day(const json_value_t *args, const char *name, bool clearable, int32_t *day, core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, name);
    core_str_t value;
    if (clearable && json_get_str(given, &value) && value.len == 0) {
        *day = 0;
        return true;
    }
    return labourtool_arg_day(args, name, day, text) != LABOURTOOL_ARG_BAD;
}

static bool read_days(const json_value_t *args, labourtool_contract_args_t *out, core_buf_t *text) {
    if (!read_day(args, "start_date", false, &out->values.start_day, text)) return false;
    if (labourtool_arg(args, "start_date") != NULL) out->given |= LABOURTOOL_GIVEN_START;
    if (!read_day(args, "end_date", true, &out->values.end_day, text)) return false;
    if (labourtool_arg(args, "end_date") != NULL) out->given |= LABOURTOOL_GIVEN_END;
    return true;
}

static bool read_small(const json_value_t *args, const char *name, uint32_t max, uint8_t *value, core_buf_t *text) {
    const json_value_t *given = labourtool_arg(args, name);
    uint32_t number = 0;
    if (given == NULL) return true;
    if (labourtool_whole_number(given, 0, max, &number)) {
        *value = (uint8_t)number;
        return true;
    }
    if (max == CONTRACTS_REFERENCE_MONTHS_MAX) return labourtool_fail(text, "reference_months: give 0 to 4.");
    labourtool_put_bad_whole(text, name, 0, max);
    return false;
}

static bool read_reference(const json_value_t *args, labourtool_contract_args_t *out, core_buf_t *text) {
    labourtool_arg_t given;
    if (!read_small(args, "reference_months", CONTRACTS_REFERENCE_MONTHS_MAX, &out->values.reference_months, text)) {
        return false;
    }
    if (labourtool_arg(args, "reference_months") != NULL) out->given |= LABOURTOOL_GIVEN_REFERENCE;
    given = labourtool_arg_month(args, "period_start", &out->values.period_start_day, text);
    if (given == LABOURTOOL_ARG_BAD) return false;
    if (given == LABOURTOOL_ARG_GIVEN) out->given |= LABOURTOOL_GIVEN_PERIOD;
    if (!read_small(args, "break_minutes", CONTRACTS_BREAK_MINUTES_MAX, &out->values.break_minutes, text)) {
        return false;
    }
    if (labourtool_arg(args, "break_minutes") != NULL) out->given |= LABOURTOOL_GIVEN_BREAK;
    return true;
}

static bool read_checks(const labourtool_run_t *run, const json_value_t *args, labourtool_contract_args_t *out,
                        core_buf_t *text) {
    labourtool_arg_t given;
    if (!read_day(args, "register_date", true, &out->values.register_day, text)) return false;
    if (labourtool_arg(args, "register_date") != NULL) out->given |= LABOURTOOL_GIVEN_REGISTER;
    if (!read_day(args, "medical_date", true, &out->values.medical_day, text)) return false;
    if (labourtool_arg(args, "medical_date") != NULL) out->given |= LABOURTOOL_GIVEN_MEDICAL;
    given = labourtool_arg_bool(args, "night_worker", &out->night_worker, text);
    if (given == LABOURTOOL_ARG_BAD) return false;
    if (given == LABOURTOOL_ARG_GIVEN) out->given |= LABOURTOOL_GIVEN_NIGHT;
    given = labourtool_arg_position(run, args, &out->values.position, text);
    if (given == LABOURTOOL_ARG_BAD) return false;
    if (given == LABOURTOOL_ARG_GIVEN) out->given |= LABOURTOOL_GIVEN_POSITION;
    return true;
}

static bool read_required(const labourtool_contract_args_t *out, core_buf_t *text) {
    if ((out->given & LABOURTOOL_GIVEN_CONTRACT) != 0) return true;
    if ((out->given & LABOURTOOL_GIVEN_PERSON) == 0) return labourtool_required("person", text);
    if ((out->given & LABOURTOOL_GIVEN_KIND) == 0) return labourtool_required("kind", text);
    if ((out->given & LABOURTOOL_GIVEN_START) == 0) return labourtool_required("start_date", text);
    if ((out->given & LABOURTOOL_GIVEN_DAILY) != 0) return true;
    if (out->values.kind == CONTRACTS_PART_TIME || out->values.kind == CONTRACTS_FULL_TIME) {
        return labourtool_required("daily_hours", text);
    }
    return true;
}

bool labourtool_read_contract_args(const labourtool_run_t *run, const json_value_t *args,
                                   labourtool_contract_args_t *out, core_buf_t *text) {
    labourtool_arg_t person;
    if (!labourtool_args_known(args, contract_names, sizeof contract_names / sizeof contract_names[0], text)) {
        return false;
    }
    if (!read_contract(run, args, out, text)) return false;
    person = labourtool_arg_person(run, args, &out->values.person, text);
    if (person == LABOURTOOL_ARG_BAD) return false;
    if (person == LABOURTOOL_ARG_GIVEN) out->given |= LABOURTOOL_GIVEN_PERSON;
    if (!read_kind(args, out, text) || !read_daily(args, out, text) || !read_days(args, out, text)) return false;
    if (!read_reference(args, out, text) || !read_checks(run, args, out, text)) return false;
    return read_required(out, text);
}
