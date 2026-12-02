#ifndef LIB_VIEW_ARGDAY_SRC_ARGDAY_INTERNAL_H
#define LIB_VIEW_ARGDAY_SRC_ARGDAY_INTERNAL_H

#include "lib/view/argday/argday.h"

args_rc argday_text(args_reader *reader, const args_field *field, const void *value, core_str_t *text);
args_rc argday_refuse(args_reader *reader, const char *text);
const char *argday_bad(const args_field *field);

#endif
