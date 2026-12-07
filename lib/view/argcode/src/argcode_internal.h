#ifndef LIB_VIEW_ARGCODE_SRC_ARGCODE_INTERNAL_H
#define LIB_VIEW_ARGCODE_SRC_ARGCODE_INTERNAL_H

#include <stddef.h>

#include "lib/view/argcode/argcode.h"

typedef bool (*argcode_shape)(core_str_t code);

typedef struct argcode_compacted {
    char bytes[ARGCODE_IBAN_MAX];
    size_t length;
} argcode_compacted;

args_rc argcode_broken(args_reader *reader);
args_rc argcode_refuse(args_reader *reader, const args_field *field);
args_rc argcode_text(args_reader *reader, const args_field *field, const void *out, core_str_t *text);
args_rc argcode_shaped(args_reader *reader, const args_field *field, core_str_t *value, argcode_shape shape);
args_rc argcode_keep(args_reader *reader, core_str_t given, const argcode_compacted *code, core_str_t *value);
bool argcode_compact(core_str_t given, argcode_compacted *code);
bool argcode_compact_strict(core_str_t given, argcode_compacted *code);
args_rc argcode_invoice_code(args_reader *reader, const args_field *field, core_str_t *value, argcode_shape shape);
char argcode_upper(char symbol);
bool argcode_digit(char symbol);
bool argcode_capital(char symbol);
bool argcode_capital_or_digit(char symbol);
bool argcode_digits(core_str_t text, size_t from, size_t end);
bool argcode_capitals(core_str_t text, size_t from, size_t end);
bool argcode_capitals_or_digits(core_str_t text, size_t from);

#endif
