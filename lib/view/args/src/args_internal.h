#ifndef LIB_VIEW_ARGS_SRC_ARGS_INTERNAL_H
#define LIB_VIEW_ARGS_SRC_ARGS_INTERNAL_H

#include "lib/view/args/args.h"

bool args_can_read(const args_reader *reader);
void args_put_cstr(core_buf_t *text, const char *literal);
args_rc args_refuse(args_reader *reader, const char *text);

#endif
