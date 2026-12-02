#include <string.h>

#include "lib/view/argpick/src/argpick_internal.h"

enum { NIBBLE_BITS = 4, HEX_LETTER_BASE = 10, FIRST_DASH = 8, SECOND_DASH = 13, THIRD_DASH = 18, FOURTH_DASH = 23 };

static int hex_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return symbol - '0';
    if (symbol >= 'a' && symbol <= 'f') return symbol - 'a' + HEX_LETTER_BASE;
    if (symbol >= 'A' && symbol <= 'F') return symbol - 'A' + HEX_LETTER_BASE;
    return -1;
}

static bool dash_place(size_t index) {
    return index == FIRST_DASH || index == SECOND_DASH || index == THIRD_DASH || index == FOURTH_DASH;
}

static bool uuid_bytes(core_str_t text, uint8_t bytes[ARGPICK_UUID_BYTES]) {
    size_t nibbles = 0;
    if (text.len != ARGPICK_UUID_TEXT) return false;
    for (size_t index = 0; index < text.len; index++) {
        int nibble = hex_value(text.ptr[index]);
        if (dash_place(index)) {
            if (text.ptr[index] != '-') return false;
            continue;
        }
        if (nibble < 0) return false;
        bytes[nibbles / 2] = (uint8_t)((unsigned)(bytes[nibbles / 2] << NIBBLE_BITS) | (unsigned)nibble);
        nibbles++;
    }
    return true;
}

static args_rc give_id(args_reader *reader, const uint8_t bytes[ARGPICK_UUID_BYTES], args_ref *value) {
    uint8_t *kept = argpick_room(reader, ARGPICK_UUID_BYTES, 1, 1);
    if (kept == NULL) return argpick_broken(reader);
    memcpy(kept, bytes, ARGPICK_UUID_BYTES);
    *value = (args_ref){.number = 0, .name = {(const char *)kept, ARGPICK_UUID_BYTES}, .by_name = 0};
    return ARGS_GIVEN;
}

args_rc argpick_series(args_reader *reader, const args_field *field, args_ref *value) {
    core_str_t text = {NULL, 0};
    uint8_t bytes[ARGPICK_UUID_BYTES] = {0};
    args_rc presence = argpick_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (uuid_bytes(text, bytes)) return give_id(reader, bytes, value);
    *value = (args_ref){.number = 0, .name = text, .by_name = 1};
    return ARGS_GIVEN;
}
