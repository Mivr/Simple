#include "lib/view/argpick/src/argpick_internal.h"

args_rc argpick_broken(args_reader *reader) {
    args_fail(reader, NULL);
    return ARGS_FAILED;
}

args_rc argpick_refuse(args_reader *reader, const args_field *field) {
    args_fail(reader, field->bad != NULL ? field->bad : field->wrong);
    return ARGS_FAILED;
}

args_rc argpick_wrong(args_reader *reader, const args_field *field) {
    args_fail(reader, field->wrong);
    return ARGS_FAILED;
}

args_rc argpick_member(args_reader *reader, const args_field *field, const void *value, const json_value_t **member) {
    if (value == NULL) return argpick_broken(reader);
    return args_presence(reader, field, member);
}

args_rc argpick_text(args_reader *reader, const args_field *field, const void *value, core_str_t *text) {
    const json_value_t *member = NULL;
    args_rc presence = argpick_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (!json_get_str(member, text)) return argpick_wrong(reader, field);
    return ARGS_GIVEN;
}

void argpick_put(core_buf_t *text, const char *literal) {
    if (text == NULL || literal == NULL) return;
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void argpick_tell(args_reader *reader, const args_keys *table, core_str_t given, const char *after) {
    args_fail(reader, table->before);
    args_put_shown(reader->text, given, table->echo);
    argpick_put(reader->text, after);
}

void argpick_tell_unknown(args_reader *reader, const args_field *field, const args_keys *table, core_str_t given) {
    if (table->before == NULL) {
        (void)argpick_refuse(reader, field);
        return;
    }
    argpick_tell(reader, table, given, table->after);
}

bool argpick_fits(uint64_t number, const args_field *field) {
    if (field->high < 0) return false;
    if (field->low > 0 && number < (uint64_t)field->low) return false;
    return number <= (uint64_t)field->high;
}

bool argpick_fits_signed(int64_t number, const args_field *field) {
    return number >= field->low && number <= field->high;
}

bool argpick_exact(core_str_t given, const char *word) {
    return core_str_eq(given, core_str_from_cstr(word));
}

bool argpick_find(const args_keys *table, core_str_t given, argpick_same same, uint8_t *index) {
    if (table->names == NULL) return false;
    for (uint8_t position = 0; position < table->count; position++) {
        const char *word = table->names[position];
        if (word == NULL || !same(given, word)) continue;
        *index = position;
        return true;
    }
    return false;
}

void *argpick_room(args_reader *reader, size_t count, size_t size, size_t align) {
    if (count == 0 || size == 0 || count > SIZE_MAX / size) return NULL;
    return core_arena_alloc(reader->arena, count * size, align);
}
