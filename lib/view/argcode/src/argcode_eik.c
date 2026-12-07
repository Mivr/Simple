#include "lib/view/argcode/src/argcode_internal.h"

enum { EIK_MODULUS = 11, EIK_RETRY = 10, EIK_BRANCH_AT = 8, EIK_FIRST_WEIGHTS = 8, EIK_BRANCH_WEIGHTS = 4 };

typedef struct argcode_weights {
    const uint8_t *first;
    const uint8_t *second;
    size_t count;
} argcode_weights;

static const uint8_t eik_first[EIK_FIRST_WEIGHTS] = {1, 2, 3, 4, 5, 6, 7, 8};
static const uint8_t eik_second[EIK_FIRST_WEIGHTS] = {3, 4, 5, 6, 7, 8, 9, 10};
static const uint8_t branch_first[EIK_BRANCH_WEIGHTS] = {2, 7, 3, 5};
static const uint8_t branch_second[EIK_BRANCH_WEIGHTS] = {4, 9, 5, 7};
static const argcode_weights company_weights = {eik_first, eik_second, EIK_FIRST_WEIGHTS};
static const argcode_weights branch_weights = {branch_first, branch_second, EIK_BRANCH_WEIGHTS};

static uint32_t weighted(const char *digits, const uint8_t *weights, size_t count) {
    uint32_t sum = 0;
    for (size_t index = 0; index < count; index++) sum += (uint32_t)(digits[index] - '0') * weights[index];
    return sum % EIK_MODULUS;
}

static bool check_digit_holds(const char *digits, const argcode_weights *weights) {
    uint32_t check = weighted(digits, weights->first, weights->count);
    if (check == EIK_RETRY) check = weighted(digits, weights->second, weights->count) % EIK_RETRY;
    return check == (uint32_t)(digits[weights->count] - '0');
}

static bool eik_layout(core_str_t text) {
    if (text.ptr == NULL || (text.len != ARGCODE_EIK_SHORT && text.len != ARGCODE_EIK_LONG)) return false;
    return argcode_digits(text, 0, text.len);
}

bool argcode_eik_valid(core_str_t text) {
    if (!eik_layout(text) || !check_digit_holds(text.ptr, &company_weights)) return false;
    return text.len == ARGCODE_EIK_SHORT || check_digit_holds(text.ptr + EIK_BRANCH_AT, &branch_weights);
}

args_rc argcode_eik_shape(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_invoice_code(reader, field, value, eik_layout);
}

args_rc argcode_eik_checked(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_shaped(reader, field, value, argcode_eik_valid);
}
