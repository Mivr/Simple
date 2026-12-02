#include <string.h>

#include "lib/view/argcode/src/argcode_internal.h"

args_rc argcode_broken(args_reader *reader) {
    args_fail(reader, NULL);
    return ARGS_FAILED;
}

args_rc argcode_refuse(args_reader *reader, const args_field *field) {
    args_fail(reader, field->bad != NULL ? field->bad : field->wrong);
    return ARGS_FAILED;
}

args_rc argcode_text(args_reader *reader, const args_field *field, const void *out, core_str_t *text) {
    if (out == NULL) return argcode_broken(reader);
    return args_string(reader, field, text);
}

args_rc argcode_shaped(args_reader *reader, const args_field *field, core_str_t *value, argcode_shape shape) {
    core_str_t text = {NULL, 0};
    args_rc presence = argcode_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!shape(text)) return argcode_refuse(reader, field);
    *value = text;
    return ARGS_GIVEN;
}

static bool same_bytes(core_str_t given, const argcode_compacted *code) {
    if (given.len != code->length) return false;
    return code->length == 0 || memcmp(given.ptr, code->bytes, code->length) == 0;
}

args_rc argcode_keep(args_reader *reader, core_str_t given, const argcode_compacted *code, core_str_t *value) {
    char *copy = NULL;
    if (same_bytes(given, code)) {
        *value = given;
        return ARGS_GIVEN;
    }
    if (code->length == 0) {
        *value = (core_str_t){given.ptr, 0};
        return ARGS_GIVEN;
    }
    copy = core_arena_alloc(reader->arena, code->length, 1);
    if (copy == NULL) return argcode_broken(reader);
    memcpy(copy, code->bytes, code->length);
    *value = (core_str_t){copy, code->length};
    return ARGS_GIVEN;
}

static bool clears(const args_field *field, const argcode_compacted *code) {
    return code->length == 0 && field->low <= 0;
}

args_rc argcode_invoice_code(args_reader *reader, const args_field *field, core_str_t *value, argcode_shape shape) {
    core_str_t text = {NULL, 0};
    argcode_compacted code = {{0}, 0};
    args_rc presence = argcode_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!argcode_compact(text, &code)) return argcode_refuse(reader, field);
    if (!clears(field, &code) && !shape((core_str_t){code.bytes, code.length})) return argcode_refuse(reader, field);
    return argcode_keep(reader, text, &code, value);
}

char argcode_upper(char symbol) {
    return symbol >= 'a' && symbol <= 'z' ? (char)(symbol - 'a' + 'A') : symbol;
}

bool argcode_digit(char symbol) {
    return symbol >= '0' && symbol <= '9';
}

bool argcode_capital(char symbol) {
    return symbol >= 'A' && symbol <= 'Z';
}

bool argcode_capital_or_digit(char symbol) {
    return argcode_capital(symbol) || argcode_digit(symbol);
}
