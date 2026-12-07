#include "lib/view/argday/tests/kit.h"

#include <string.h>

enum { KIT_ARENA_BYTES = 65536, KIT_TEXT_BYTES = 4096, KIT_JSON_BYTES = 512 };

static _Alignas(64) unsigned char kit_arena_storage[KIT_ARENA_BYTES];
static char kit_text_storage[KIT_TEXT_BYTES];
static char kit_json[KIT_JSON_BYTES];
static core_arena_t kit_arena;
static core_buf_t kit_buffer;
static args_reader kit_reader;
static args_rc kit_result;

args_reader *argday_kit_open(const char *json) {
    core_str_t tail = core_str_from_cstr(json);
    if (!core_arena_init(&kit_arena, kit_arena_storage, sizeof kit_arena_storage)) return NULL;
    if (!core_buf_init(&kit_buffer, kit_text_storage, sizeof kit_text_storage)) return NULL;
    if (!args_open(&kit_reader, &kit_arena, tail, &kit_buffer)) return NULL;
    return &kit_reader;
}

const char *argday_kit_text(void) {
    return core_buf_cstr(&kit_buffer);
}

const char *kit_member(const char *name, const char *text) {
    size_t name_len = strlen(name);
    size_t text_len = strlen(text);
    if (name_len + text_len + 7 > KIT_JSON_BYTES) return "{}";
    memcpy(kit_json, "{\"", 2);
    memcpy(kit_json + 2, name, name_len);
    memcpy(kit_json + 2 + name_len, "\":\"", 3);
    memcpy(kit_json + 5 + name_len, text, text_len);
    memcpy(kit_json + 5 + name_len + text_len, "\"}", 3);
    return kit_json;
}

static const char *kit_answer(args_reader *reader) {
    if (reader == NULL) return "kit: the arguments did not open";
    if ((kit_result == ARGS_FAILED) != args_failing(reader)) return "kit: result and failing disagree";
    if (kit_result != ARGS_FAILED && core_buf_len(&kit_buffer) != 0) return "kit: a passing reader wrote";
    return argday_kit_text();
}

const char *kit_day(kit_day_reader read, const char *json, const args_field *field, int32_t *value) {
    args_reader *reader = argday_kit_open(json);
    kit_result = read(reader, field, value);
    return kit_answer(reader);
}

const char *kit_minutes(kit_minutes_reader read, const char *json, const args_field *field, uint16_t *value) {
    args_reader *reader = argday_kit_open(json);
    kit_result = read(reader, field, value);
    return kit_answer(reader);
}

args_rc kit_last(void) {
    return kit_result;
}
