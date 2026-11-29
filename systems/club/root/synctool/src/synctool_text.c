#include "systems/club/root/synctool/src/synctool_impl.h"

void synctool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

static bool continuation_byte(char c) {
    return ((unsigned char)c & 0xC0u) == 0x80u;
}

void synctool_put_echo(core_buf_t *text, core_str_t value) {
    size_t n = value.len;
    if (n > SYNCTOOL_ECHO_BYTES) {
        n = SYNCTOOL_ECHO_BYTES;
        while (n > 0 && continuation_byte(value.ptr[n])) n--;
    }
    core_buf_put(text, value.ptr, n);
}

void synctool_put_error(core_buf_t *text, bool *is_error, const char *message) {
    synctool_put(text, message);
    *is_error = true;
}

void synctool_put_bad_argument(core_buf_t *text, bool *is_error, core_str_t key, const char *rest) {
    synctool_put(text, "Bad argument ");
    synctool_put_echo(text, key);
    synctool_put_error(text, is_error, rest);
}

static char ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') return (char)(c - 'A' + 'a');
    return c;
}

bool synctool_same_name(const char *name, core_str_t value) {
    core_str_t own = core_str_from_cstr(name);
    size_t i;
    if (own.len != value.len) return false;
    for (i = 0; i < own.len; i++) {
        if (ascii_lower(own.ptr[i]) != ascii_lower(value.ptr[i])) return false;
    }
    return true;
}

bool synctool_arguments_are_an_object(const json_value_t *args) {
    return args == NULL || json_type(args) == JSON_OBJECT;
}
