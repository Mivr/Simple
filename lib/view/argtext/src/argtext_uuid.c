#include "lib/view/argtext/src/argtext_internal.h"

enum { DASHES = 4 };

static const uint8_t pair_start[ARGTEXT_UUID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t dash_place[DASHES] = {8, 13, 18, 23};

static bool dashes_in_place(const char *text) {
    for (size_t index = 0; index < DASHES; index++) {
        if (text[dash_place[index]] != '-') return false;
    }
    return true;
}

bool argtext_uuid_parse(core_str_t text, uint8_t bytes[ARGTEXT_UUID_BYTES]) {
    uint8_t parsed[ARGTEXT_UUID_BYTES];
    if (text.ptr == NULL || text.len != ARGTEXT_UUID_TEXT || !dashes_in_place(text.ptr)) return false;
    for (size_t index = 0; index < ARGTEXT_UUID_BYTES; index++) {
        if (!argtext_hex_pair(text.ptr + pair_start[index], &parsed[index])) return false;
    }
    for (size_t index = 0; index < ARGTEXT_UUID_BYTES; index++) bytes[index] = parsed[index];
    return true;
}

args_rc argtext_uuid(args_reader *reader, const args_field *field, uint8_t value[ARGTEXT_UUID_BYTES]) {
    core_str_t text = {NULL, 0};
    args_rc presence = argtext_text_member(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!argtext_uuid_parse(text, value)) return argtext_refuse(reader, field);
    return ARGS_GIVEN;
}
