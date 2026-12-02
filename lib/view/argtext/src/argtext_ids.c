#include "lib/view/argtext/src/argtext_internal.h"

enum { DECIMAL_BASE = 10, REQUEST_PREFIX_BYTES = 2 };

typedef bool (*argtext_number_text)(core_str_t text, uint64_t *number);

static bool whole_id(uint64_t number) {
    return number >= 1 && number <= UINT32_MAX;
}

static bool request_digits(core_str_t digits, uint64_t *number) {
    uint64_t total = 0;
    if (digits.len == 0) return false;
    for (size_t index = 0; index < digits.len; index++) {
        if (!argtext_digit(digits.ptr[index])) return false;
        total = total * DECIMAL_BASE + (uint64_t)(digits.ptr[index] - '0');
        if (total > UINT32_MAX) return false;
    }
    if (total == 0) return false;
    *number = total;
    return true;
}

static bool request_text(core_str_t text, uint64_t *number) {
    core_str_t digits = core_str_trim(text);
    bool prefixed = digits.len >= REQUEST_PREFIX_BYTES && (digits.ptr[0] == 'R' || digits.ptr[0] == 'r');
    if (prefixed && digits.ptr[1] == '-') {
        digits.ptr += REQUEST_PREFIX_BYTES;
        digits.len -= REQUEST_PREFIX_BYTES;
    }
    return request_digits(digits, number);
}

static bool product_digits(core_str_t digits, uint64_t *number) {
    uint64_t total = 0;
    if (digits.len == 0 || digits.len > ARGTEXT_PRODUCT_DIGITS_MAX) return false;
    if (digits.len > 1 && digits.ptr[0] == '0') return false;
    for (size_t index = 0; index < digits.len; index++) {
        if (!argtext_digit(digits.ptr[index])) return false;
        total = total * DECIMAL_BASE + (uint64_t)(digits.ptr[index] - '0');
    }
    if (!whole_id(total)) return false;
    *number = total;
    return true;
}

static bool product_text(core_str_t text, uint64_t *number) {
    core_str_t prefix = core_str_from_cstr("new-");
    uint64_t key = 0;
    uint64_t digits = 0;
    if (core_str_starts_with(text, prefix)) {
        text.ptr += prefix.len;
        text.len -= prefix.len;
        key = ARGTEXT_PRODUCT_KEY;
    }
    if (!product_digits(text, &digits)) return false;
    *number = key | digits;
    return true;
}

static bool number_member(const json_value_t *member, uint64_t *number) {
    uint64_t read = 0;
    if (!json_get_u64(member, &read) || !whole_id(read)) return false;
    *number = read;
    return true;
}

static args_rc text_or_number(args_reader *reader, const args_field *field, uint64_t *value,
                              argtext_number_text parse) {
    const json_value_t *member = NULL;
    core_str_t text = {NULL, 0};
    bool parsed = false;
    args_rc presence = value == NULL ? argtext_broken(reader) : args_presence(reader, field, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_get_str(member, &text)) {
        parsed = parse(text, value);
    } else if (json_type(member) == JSON_NUMBER) {
        parsed = number_member(member, value);
    } else {
        args_fail(reader, field->wrong);
        return ARGS_FAILED;
    }
    return parsed ? ARGS_GIVEN : argtext_refuse(reader, field);
}

args_rc argtext_request_id(args_reader *reader, const args_field *field, uint64_t *value) {
    return text_or_number(reader, field, value, request_text);
}

args_rc argtext_product_id(args_reader *reader, const args_field *field, uint64_t *value) {
    return text_or_number(reader, field, value, product_text);
}
