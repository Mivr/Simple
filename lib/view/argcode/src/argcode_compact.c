#include "lib/view/argcode/src/argcode_internal.h"

bool argcode_compact(core_str_t given, argcode_compacted *code) {
    code->length = 0;
    for (size_t index = 0; index < given.len; index++) {
        if (given.ptr[index] == ' ') continue;
        if (code->length == ARGCODE_IBAN_MAX) return false;
        code->bytes[code->length++] = argcode_upper(given.ptr[index]);
    }
    return true;
}

bool argcode_compact_strict(core_str_t given, argcode_compacted *code) {
    code->length = 0;
    if (given.len > ARGCODE_ACCOUNT_TEXT_MAX) return false;
    for (size_t index = 0; index < given.len; index++) {
        char symbol = argcode_upper(given.ptr[index]);
        if (symbol == ' ') continue;
        if (!argcode_capital_or_digit(symbol) || code->length == ARGCODE_IBAN_MAX) return false;
        code->bytes[code->length++] = symbol;
    }
    return true;
}

bool argcode_digits(core_str_t text, size_t from, size_t end) {
    for (size_t index = from; index < end && index < text.len; index++) {
        if (!argcode_digit(text.ptr[index])) return false;
    }
    return true;
}

bool argcode_capitals(core_str_t text, size_t from, size_t end) {
    for (size_t index = from; index < end && index < text.len; index++) {
        if (!argcode_capital(text.ptr[index])) return false;
    }
    return true;
}

bool argcode_capitals_or_digits(core_str_t text, size_t from) {
    for (size_t index = from; index < text.len; index++) {
        if (!argcode_capital_or_digit(text.ptr[index])) return false;
    }
    return true;
}
