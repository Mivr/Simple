#include "lib/view/argnum/src/argnum_internal.h"

args_rc argnum_broken(args_reader *reader) {
    args_fail(reader, NULL);
    return ARGS_FAILED;
}

args_rc argnum_member_text(args_reader *reader, const args_field *field, argnum_types types, core_str_t *text) {
    const json_value_t *member = NULL;
    args_rc presence = args_presence(reader, field, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (types != ARGNUM_STRING_ONLY && json_number_text(member, text)) return ARGS_GIVEN;
    if (types != ARGNUM_NUMBER_ONLY && json_get_str(member, text)) return ARGS_GIVEN;
    args_fail(reader, field->wrong);
    return ARGS_FAILED;
}

args_rc argnum_refuse(args_reader *reader, const args_field *field) {
    args_fail(reader, field->bad != NULL ? field->bad : field->wrong);
    return ARGS_FAILED;
}

bool argnum_within(int64_t number, const args_field *field) {
    return number >= field->low && number <= field->high;
}
