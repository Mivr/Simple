#include "lib/view/args/src/args_internal.h"

bool args_open(args_reader *reader, core_arena_t *arena, core_str_t tail, core_buf_t *text) {
    json_limits_t limits = json_limits_default();
    const json_value_t *root = NULL;
    if (reader == NULL) return false;
    *reader = (args_reader){.arena = arena, .text = text, .failed = true};
    if (arena == NULL || text == NULL) return false;
    if (json_parse(arena, tail, &limits, &root, NULL) != JSON_OK) return false;
    if (json_type(root) != JSON_OBJECT) return false;
    reader->root = root;
    reader->failed = false;
    return true;
}

bool args_can_read(const args_reader *reader) {
    return reader != NULL && !reader->failed && reader->root != NULL;
}

void args_put_cstr(core_buf_t *text, const char *literal) {
    if (literal == NULL) return;
    core_buf_put_str(text, core_str_from_cstr(literal));
}

const json_value_t *args_value(const args_reader *reader, const char *name) {
    if (reader == NULL || name == NULL) return NULL;
    return json_obj_get(reader->root, core_str_from_cstr(name));
}

void args_fail(args_reader *reader, const char *text) {
    if (reader == NULL || reader->failed) return;
    reader->failed = true;
    args_put_cstr(reader->text, text);
}

void args_fail_named(args_reader *reader, const char *name, const char *rest) {
    if (reader == NULL || reader->failed) return;
    reader->failed = true;
    args_put_cstr(reader->text, name);
    args_put_cstr(reader->text, rest);
}

args_rc args_refuse(args_reader *reader, const char *text) {
    args_fail(reader, text);
    return ARGS_FAILED;
}

bool args_failing(const args_reader *reader) {
    return reader == NULL || reader->failed;
}
