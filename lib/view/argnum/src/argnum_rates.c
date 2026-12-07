#include "lib/view/argnum/src/argnum_internal.h"

enum { DECIMAL_BASE = 10, RATE_TEXT_MIN = 4, RATE_TEXT_MAX = 5, RATE_POINT_FROM_END = 3 };

typedef bool (*argnum_small_parse)(core_str_t text, uint64_t *number);

typedef struct argnum_small_rule {
    argnum_types types;
    argnum_small_parse parse;
} argnum_small_rule;

static bool rate_hundredths(core_str_t text, uint64_t *hundredths) {
    uint64_t number = 0;
    size_t point = 0;
    if (text.len < RATE_TEXT_MIN || text.len > RATE_TEXT_MAX) return false;
    point = text.len - RATE_POINT_FROM_END;
    if (text.ptr[point] != '.') return false;
    for (size_t position = 0; position < text.len; position++) {
        if (position == point) continue;
        if (!argnum_digit(text.ptr[position])) return false;
        number = number * DECIMAL_BASE + (uint64_t)(text.ptr[position] - '0');
    }
    *hundredths = number;
    return true;
}

static bool daily_quarters(core_str_t text, uint64_t *quarters) {
    uint64_t hundredths = 0;
    if (!argnum_hundredths(text, ARGNUM_DAILY_HOURS_DIGITS, &hundredths)) return false;
    if (hundredths % ARGNUM_QUARTER_HUNDREDTHS != 0) return false;
    *quarters = hundredths / ARGNUM_QUARTER_HUNDREDTHS;
    return true;
}

static const argnum_small_rule vat_rate_rule = {ARGNUM_STRING_ONLY, rate_hundredths};
static const argnum_small_rule daily_hours_rule = {ARGNUM_NUMBER_ONLY, daily_quarters};

static args_rc read_small(args_reader *reader, const args_field *field, uint16_t *value,
                          const argnum_small_rule *rule) {
    core_str_t text = {NULL, 0};
    uint64_t number = 0;
    args_rc given = value == NULL ? argnum_broken(reader) : argnum_member_text(reader, field, rule->types, &text);
    if (given != ARGS_GIVEN) return given;
    if (!rule->parse(text, &number) || !argnum_within((int64_t)number, field)) return argnum_refuse(reader, field);
    *value = (uint16_t)number;
    return ARGS_GIVEN;
}

args_rc argnum_vat_rate(args_reader *reader, const args_field *field, uint16_t *value) {
    return read_small(reader, field, value, &vat_rate_rule);
}

args_rc argnum_daily_hours(args_reader *reader, const args_field *field, uint16_t *value) {
    return read_small(reader, field, value, &daily_hours_rule);
}
