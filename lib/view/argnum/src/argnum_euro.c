#include "lib/view/argnum/src/argnum_internal.h"

typedef struct argnum_amount_rule {
    size_t unit_digits;
    argnum_types types;
    bool minus_allowed;
} argnum_amount_rule;

static const argnum_amount_rule euro_7_rule = {ARGNUM_EURO_7_DIGITS, ARGNUM_NUMBER_ONLY, false};
static const argnum_amount_rule euro_9_rule = {ARGNUM_EURO_9_DIGITS, ARGNUM_NUMBER_ONLY, false};
static const argnum_amount_rule amount_12_rule = {ARGNUM_AMOUNT_12_DIGITS, ARGNUM_NUMBER_ONLY, true};
static const argnum_amount_rule cents_9_rule = {ARGNUM_CENTS_9_DIGITS, ARGNUM_NUMBER_ONLY, true};
static const argnum_amount_rule pos_price_rule = {ARGNUM_POS_PRICE_DIGITS, ARGNUM_NUMBER_OR_STRING, false};

static args_rc read_amount(args_reader *reader, const args_field *field, int64_t *value,
                           const argnum_amount_rule *rule) {
    core_str_t text = {NULL, 0};
    uint64_t size = 0;
    int64_t amount = 0;
    bool negative = false;
    args_rc given = value == NULL ? argnum_broken(reader) : argnum_member_text(reader, field, rule->types, &text);
    if (given != ARGS_GIVEN) return given;
    negative = rule->minus_allowed && text.len > 0 && text.ptr[0] == '-';
    if (negative) {
        text.ptr++;
        text.len--;
    }
    if (!argnum_hundredths(text, rule->unit_digits, &size)) return argnum_refuse(reader, field);
    amount = negative ? -(int64_t)size : (int64_t)size;
    if (!argnum_within(amount, field)) return argnum_refuse(reader, field);
    *value = amount;
    return ARGS_GIVEN;
}

args_rc argnum_euro_7(args_reader *reader, const args_field *field, int64_t *value) {
    return read_amount(reader, field, value, &euro_7_rule);
}

args_rc argnum_euro_9(args_reader *reader, const args_field *field, int64_t *value) {
    return read_amount(reader, field, value, &euro_9_rule);
}

args_rc argnum_amount_12(args_reader *reader, const args_field *field, int64_t *value) {
    return read_amount(reader, field, value, &amount_12_rule);
}

args_rc argnum_cents_9(args_reader *reader, const args_field *field, int64_t *value) {
    return read_amount(reader, field, value, &cents_9_rule);
}

args_rc argnum_pos_price(args_reader *reader, const args_field *field, int64_t *value) {
    return read_amount(reader, field, value, &pos_price_rule);
}
