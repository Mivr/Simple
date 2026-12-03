#include "tools/parity/case/case.h"

static const char hex_digits[] = "0123456789abcdef";

static const char *named_escape(unsigned char byte) {
    switch (byte) {
    case '\\':
        return "\\\\";
    case '\n':
        return "\\n";
    case '\r':
        return "\\r";
    case '\t':
        return "\\t";
    default:
        return NULL;
    }
}

static void put_byte(core_buf_t *out, unsigned char byte) {
    const char *named = named_escape(byte);
    char hex[4] = {'\\', 'x', hex_digits[byte >> 4], hex_digits[byte & 0x0Fu]};
    if (named != NULL) {
        core_buf_put_str(out, core_str_from_cstr(named));
    } else if (byte < 0x20u || byte == 0x7Fu) {
        core_buf_put(out, hex, sizeof hex);
    } else {
        core_buf_put_char(out, (char)byte);
    }
}

void case_put_escaped(core_buf_t *out, core_str_t text) {
    if (text.ptr == NULL) {
        return;
    }
    for (size_t index = 0; index < text.len; index++) {
        put_byte(out, (unsigned char)text.ptr[index]);
    }
}

void case_put_head(core_buf_t *out, core_str_t case_id) {
    core_buf_put_str(out, core_str_from_cstr("case "));
    case_put_escaped(out, case_id);
    core_buf_put_char(out, '\n');
}

void case_put_line(core_buf_t *out, uint32_t step_number, bool is_error, core_str_t text) {
    core_buf_put_u64(out, step_number);
    core_buf_put_str(out, core_str_from_cstr(is_error ? " 1 " : " 0 "));
    case_put_escaped(out, text);
    core_buf_put_char(out, '\n');
}
