#ifndef LIB_VIEW_ARGNUM_SRC_ARGNUM_INTERNAL_H
#define LIB_VIEW_ARGNUM_SRC_ARGNUM_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/view/argnum/argnum.h"

typedef enum argnum_types { ARGNUM_NUMBER_ONLY = 0, ARGNUM_NUMBER_OR_STRING, ARGNUM_STRING_ONLY } argnum_types;

args_rc argnum_member_text(args_reader *reader, const args_field *field, argnum_types types, core_str_t *text);
args_rc argnum_broken(args_reader *reader);
args_rc argnum_refuse(args_reader *reader, const args_field *field);
bool argnum_within(int64_t number, const args_field *field);
bool argnum_digit(char symbol);
bool argnum_hundredths(core_str_t text, size_t unit_digits, uint64_t *hundredths);

#endif
