#include "lib/view/argpick/src/argpick_internal.h"

static bool read_id(const json_value_t *array, size_t index, const args_field *field, uint32_t *read) {
    uint64_t number = 0;
    if (!argpick_whole(json_at(array, index), ARGPICK_WHOLE_DIGITS, &number) || !argpick_fits(number, field)) {
        return false;
    }
    *read = (uint32_t)number;
    return true;
}

static bool seen_before(const json_value_t *array, size_t index, const args_field *field, uint32_t wanted) {
    uint32_t earlier = 0;
    for (size_t position = 0; position < index; position++) {
        if (read_id(array, position, field, &earlier) && earlier == wanted) return true;
    }
    return false;
}

static bool ids_valid(const json_value_t *array, const args_field *field) {
    uint32_t number = 0;
    for (size_t index = 0; index < json_len(array); index++) {
        if (!read_id(array, index, field, &number) || seen_before(array, index, field, number)) return false;
    }
    return true;
}

static args_rc keep_ids(args_reader *reader, const args_field *field, const json_value_t *array, argpick_ids *value) {
    size_t count = json_len(array);
    uint32_t *ids = argpick_room(reader, count, sizeof *ids, _Alignof(uint32_t));
    if (count > 0 && ids == NULL) return argpick_broken(reader);
    for (size_t index = 0; index < count; index++) (void)read_id(array, index, field, &ids[index]);
    value->ids = ids;
    value->used = (uint32_t)count;
    return ARGS_GIVEN;
}

args_rc argpick_distinct_ids(args_reader *reader, const args_field *field, argpick_ids *value) {
    const json_value_t *member = NULL;
    size_t count = 0;
    args_rc presence = argpick_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_type(member) != JSON_ARRAY) return argpick_wrong(reader, field);
    count = json_len(member);
    if (count < value->least || count > value->most) return argpick_refuse(reader, field);
    if (!ids_valid(member, field)) return argpick_refuse(reader, field);
    return keep_ids(reader, field, member, value);
}
