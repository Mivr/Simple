#include <string.h>

#include "lib/view/argpick/src/argpick_internal.h"

enum { INDEX_TEXT = 24 };

static size_t append(char *room, size_t used, core_str_t part) {
    size_t left = ARGS_PREFIXED_MAX - used;
    size_t take = part.len < left ? part.len : left;
    if (take > 0) memcpy(room + used, part.ptr, take);
    return used + take;
}

static core_str_t index_text(char *room, uint32_t index) {
    core_buf_t text;
    if (!core_buf_init(&text, room, INDEX_TEXT)) return (core_str_t){NULL, 0};
    core_buf_put_u64(&text, index);
    return core_buf_str(&text);
}

static bool known_with_prefix(args_reader *reader, const args_field *field, const argpick_walk *value,
                              const json_value_t *record) {
    char prefix[ARGS_PREFIXED_MAX];
    char number[INDEX_TEXT];
    size_t used = append(prefix, 0, core_str_from_cstr(field->name));
    used = append(prefix, used, core_str_from_cstr("["));
    used = append(prefix, used, index_text(number, value->next));
    used = append(prefix, used, core_str_from_cstr("]."));
    return args_known_in(reader, record, value->keys, (core_str_t){prefix, used});
}

static bool all_listed(const args_keys *keys, const json_value_t *record) {
    uint8_t index = 0;
    for (size_t position = 0; position < json_len(record); position++) {
        if (!argpick_find(keys, json_key_at(record, position), argpick_exact, &index)) return false;
    }
    return true;
}

static args_rc refuse_record(args_reader *reader, const args_field *field, const argpick_walk *value) {
    char number[INDEX_TEXT];
    if (value->record_text == NULL) return argpick_refuse(reader, field);
    args_fail(reader, field->name);
    argpick_put(reader->text, "[");
    core_buf_put_str(reader->text, index_text(number, value->next));
    argpick_put(reader->text, "]");
    argpick_put(reader->text, value->record_text);
    return ARGS_FAILED;
}

static args_rc check_record(args_reader *reader, const args_field *field, argpick_walk *value,
                            const json_value_t *record) {
    if (json_type(record) != JSON_OBJECT) return refuse_record(reader, field, value);
    if (value->record_text != NULL && !all_listed(value->keys, record)) return refuse_record(reader, field, value);
    if (value->record_text == NULL && !known_with_prefix(reader, field, value, record)) return ARGS_FAILED;
    value->record = record;
    value->next++;
    return ARGS_GIVEN;
}

args_rc argpick_records(args_reader *reader, const args_field *field, argpick_walk *value) {
    const json_value_t *member = NULL;
    size_t count = 0;
    args_rc presence = ARGS_FAILED;
    if (value != NULL && value->keys == NULL) return argpick_broken(reader);
    presence = argpick_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_type(member) != JSON_ARRAY) return argpick_wrong(reader, field);
    count = json_len(member);
    if (count < value->least || count > value->most) return argpick_refuse(reader, field);
    value->count = (uint32_t)count;
    value->record = NULL;
    if (value->next >= count) return ARGS_GIVEN;
    return check_record(reader, field, value, json_at(member, value->next));
}
