#include "lib/view/argday/src/argday_internal.h"

args_rc argday_refuse(args_reader *reader, const char *text) {
    args_fail(reader, text);
    return ARGS_FAILED;
}

args_rc argday_text(args_reader *reader, const args_field *field, const void *value, core_str_t *text) {
    if (value == NULL) return argday_refuse(reader, NULL);
    return args_string(reader, field, text);
}

const char *argday_bad(const args_field *field) {
    return field->bad != NULL ? field->bad : field->wrong;
}
