#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum { CONTROL_LAST = 0x1F, DELETE_BYTE = 0x7F };

bool icash_parse_menu_text_is(core_str_t text, const char *literal) {
    return core_str_eq(text, core_str_from_cstr(literal));
}

static bool text_starts(core_str_t text, const char *literal) {
    return core_str_starts_with(text, core_str_from_cstr(literal));
}

int32_t icash_parse_menu_clamp(int64_t value) {
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

uint8_t icash_parse_menu_message_class(core_str_t text) {
    if (icash_parse_menu_text_is(text, "Session expired") || icash_parse_menu_text_is(text, "Missing value for ses")) {
        return MENU_MESSAGE_SESSION_LOST;
    }
    if (text_starts(text, "Access denied") || icash_parse_menu_text_is(text, "Authentication Error")) {
        return MENU_MESSAGE_ACCESS_DENIED;
    }
    if (icash_parse_menu_text_is(text, "Bad signature or nonce")) return MENU_MESSAGE_BAD_SIGNATURE;
    if (text_starts(text, "sort must be in list")) return MENU_MESSAGE_SORT_REFUSED;
    return MENU_MESSAGE_OTHER;
}

uint8_t icash_parse_menu_reason(core_str_t text, char reason[ICASH_REASON_BYTES]) {
    size_t keep = icash_text_cut(text, ICASH_REASON_BYTES);
    memset(reason, 0, ICASH_REASON_BYTES);
    for (size_t index = 0; index < keep; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        reason[index] = byte <= CONTROL_LAST || byte == DELETE_BYTE ? ' ' : (char)byte;
    }
    return (uint8_t)keep;
}
