#include "lib/view/args/src/args_internal.h"

static const char *bad_text(const args_field *field) {
    return field->bad != NULL ? field->bad : field->wrong;
}

static bool u64_within(uint64_t read, const args_field *field) {
    if (field->high < 0) return false;
    if (field->low > 0 && read < (uint64_t)field->low) return false;
    return read <= (uint64_t)field->high;
}

static bool i64_within(int64_t read, const args_field *field) {
    return read >= field->low && read <= field->high;
}

args_rc args_presence(args_reader *reader, const args_field *field, const json_value_t **value) {
    const json_value_t *member = NULL;
    if (!args_can_read(reader) || field == NULL || field->name == NULL || value == NULL) {
        return args_refuse(reader, NULL);
    }
    member = args_value(reader, field->name);
    if (member != NULL) {
        *value = member;
        return ARGS_GIVEN;
    }
    if (field->missing == NULL) return ARGS_ABSENT;
    return args_refuse(reader, field->missing);
}

static args_rc read_member(args_reader *reader, const args_field *field, const void *out,
                           const json_value_t **member) {
    if (out == NULL) return args_refuse(reader, NULL);
    return args_presence(reader, field, member);
}

args_rc args_bool(args_reader *reader, const args_field *field, bool *value) {
    const json_value_t *member = NULL;
    bool read = false;
    args_rc presence = read_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (!json_get_bool(member, &read)) return args_refuse(reader, field->wrong);
    *value = read;
    return ARGS_GIVEN;
}

args_rc args_u64(args_reader *reader, const args_field *field, uint64_t *value) {
    const json_value_t *member = NULL;
    uint64_t read = 0;
    args_rc presence = read_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_type(member) != JSON_NUMBER) return args_refuse(reader, field->wrong);
    if (!json_get_u64(member, &read) || !u64_within(read, field)) return args_refuse(reader, bad_text(field));
    *value = read;
    return ARGS_GIVEN;
}

args_rc args_i64(args_reader *reader, const args_field *field, int64_t *value) {
    const json_value_t *member = NULL;
    int64_t read = 0;
    args_rc presence = read_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_type(member) != JSON_NUMBER) return args_refuse(reader, field->wrong);
    if (!json_get_i64(member, &read) || !i64_within(read, field)) return args_refuse(reader, bad_text(field));
    *value = read;
    return ARGS_GIVEN;
}

args_rc args_string(args_reader *reader, const args_field *field, core_str_t *value) {
    const json_value_t *member = NULL;
    core_str_t read = {NULL, 0};
    args_rc presence = read_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (!json_get_str(member, &read)) return args_refuse(reader, field->wrong);
    *value = read;
    return ARGS_GIVEN;
}
