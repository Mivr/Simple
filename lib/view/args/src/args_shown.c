#include "lib/view/args/src/args_internal.h"

enum { CONTINUATION_MASK = 0xC0, CONTINUATION_BYTE = 0x80, FIRST_PRINTABLE = 0x20, DELETE_BYTE = 0x7F };

typedef char (*args_byte_map)(char byte);

static bool continues_character(char byte) {
    return ((unsigned char)byte & CONTINUATION_MASK) == CONTINUATION_BYTE;
}

static size_t shown_bytes(core_str_t value) {
    size_t shown = ARGS_SHOWN_MAX;
    if (value.len <= ARGS_SHOWN_MAX) return value.len;
    while (shown > 0 && continues_character(value.ptr[shown])) shown--;
    return shown;
}

static char question_for_control(char byte) {
    unsigned char code = (unsigned char)byte;
    return code < FIRST_PRINTABLE || code == DELETE_BYTE ? '?' : byte;
}

static char space_for_control(char byte) {
    return (unsigned char)byte < FIRST_PRINTABLE ? ' ' : byte;
}

static void put_mapped(core_buf_t *text, core_str_t value, size_t shown, args_byte_map map) {
    for (size_t index = 0; index < shown; index++) core_buf_put_char(text, map(value.ptr[index]));
}

static void put_cut_mark(core_buf_t *text, core_str_t value, size_t shown) {
    if (shown < value.len) args_put_cstr(text, "...");
}

static void put_space_dash(core_buf_t *text, core_str_t value, size_t shown) {
    if (shown == 0) core_buf_put_char(text, '-');
    put_mapped(text, value, shown, space_for_control);
    put_cut_mark(text, value, shown);
}

void args_put_shown(core_buf_t *text, core_str_t value, uint8_t echo) {
    core_str_t shown_value = value.ptr == NULL ? (core_str_t){"", 0} : value;
    size_t shown = shown_bytes(shown_value);
    if (text == NULL) return;
    switch (echo) {
    case ARGS_ECHO_RAW:
    case ARGS_ECHO_KEEP_CONTROL: core_buf_put(text, shown_value.ptr, shown); break;
    case ARGS_ECHO_MARK_CUT:
        put_mapped(text, shown_value, shown, question_for_control);
        put_cut_mark(text, shown_value, shown);
        break;
    case ARGS_ECHO_QUESTION: put_mapped(text, shown_value, shown, question_for_control); break;
    case ARGS_ECHO_SPACE_DASH: put_space_dash(text, shown_value, shown); break;
    default: break;
    }
}
