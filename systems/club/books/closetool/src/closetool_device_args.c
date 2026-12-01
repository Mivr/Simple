#include <string.h>

#include "systems/club/books/closetool/src/closetool_device_args.h"

static const char *const vendor_words[] = {"datecs", "daisy", "other"};
static const char *const register_words[] = {"door", "bar", "other"};
static const char *const mirror_words[] = {"pos", "none"};

static bool lower_or_digit(char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-';
}

static bool label_ok(core_str_t label) {
    size_t position;
    if (label.len == 0 || label.len > FISCAL_LABEL_MAX || label.ptr[0] < 'a' || label.ptr[0] > 'z') return false;
    for (position = 1; position < label.len; position++) {
        if (!lower_or_digit(label.ptr[position])) return false;
    }
    return true;
}

static bool read_label(const json_value_t *args, closetool_device_args_t *out, core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, "label");
    if (given == NULL) return true;
    out->has_label = json_get_str(given, &out->label) && label_ok(out->label);
    if (out->has_label) return true;
    return closetool_fail(text, "label: give 1 to 16 lower-case letters, digits or '-', starting with a letter.");
}

static char upper(char byte) {
    return byte >= 'a' && byte <= 'z' ? (char)(byte - 'a' + 'A') : byte;
}

static bool alnum(char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9');
}

static bool read_code(const json_value_t *args, const char *name, bool empty_ok, closetool_code_t *out,
                      core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, name);
    core_str_t value;
    size_t position;
    if (given == NULL) return true;
    out->given = json_get_str(given, &value) && value.len <= FISCAL_SERIAL_MAX && (empty_ok || value.len > 0);
    for (position = 0; out->given && position < value.len; position++) {
        out->given = alnum(value.ptr[position]);
        out->bytes[position] = upper(value.ptr[position]);
    }
    out->len = out->given ? (uint8_t)value.len : 0;
    if (out->given) return true;
    closetool_put(text, name);
    return closetool_fail(text, ": give 1 to 16 letters and digits.");
}

static bool read_word(const json_value_t *args, const char *name, const char *const *words, size_t n_words,
                      uint8_t *out, const char *error, core_buf_t *text) {
    uint8_t choice = 0;
    closetool_arg_t given = closetool_arg_word(args, name, words, n_words, &choice);
    if (given == CLOSETOOL_ARG_BAD) return closetool_fail(text, error);
    if (given == CLOSETOOL_ARG_GIVEN) *out = (uint8_t)(choice + 1u);
    return true;
}

static bool read_pos(const json_value_t *args, closetool_device_args_t *out, core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, "pos_register");
    uint64_t value = 0;
    if (given == NULL) return true;
    if (!closetool_whole(given, 1, CLOSETOOL_SHORT_MAX, &value)) {
        closetool_put_bad_whole(text, "pos_register", 1, CLOSETOOL_SHORT_MAX);
        return false;
    }
    out->has_pos = true;
    out->pos_register = (uint16_t)value;
    return true;
}

static bool read_kinds(const json_value_t *args, closetool_device_args_t *out, core_buf_t *text) {
    if (!read_word(args, "vendor", vendor_words, 3, &out->vendor, "vendor: give datecs, daisy or other.", text)) {
        return false;
    }
    if (!read_word(args, "register", register_words, 3, &out->register_kind, "register: give door, bar or other.",
                   text)) {
        return false;
    }
    return read_word(args, "mirror", mirror_words, 2, &out->mirror, "mirror: give pos or none.", text);
}

static bool read_days(const json_value_t *args, closetool_device_args_t *out, core_buf_t *text) {
    closetool_arg_t given = closetool_arg_day(args, "from_date", false, &out->from_day, text);
    if (given == CLOSETOOL_ARG_BAD) return false;
    out->has_from = given == CLOSETOOL_ARG_GIVEN;
    given = closetool_arg_day(args, "to_date", true, &out->to_day, text);
    out->has_to = given == CLOSETOOL_ARG_GIVEN;
    return given != CLOSETOOL_ARG_BAD;
}

bool closetool_read_device_args(const closetool_run_t *run, const json_value_t *args, closetool_device_args_t *out,
                                core_buf_t *text) {
    static const char *const names[] = {"device", "label", "vendor", "register", "mirror",
                                        "pos_register", "serial", "fiscal_memory", "from_date", "to_date"};
    memset(out, 0, sizeof *out);
    if (!closetool_args_known(args, names, sizeof names / sizeof names[0], text)) return false;
    if (closetool_arg_device(run, args, &out->device, text) == CLOSETOOL_ARG_BAD) return false;
    if (!read_label(args, out, text) || !read_kinds(args, out, text) || !read_pos(args, out, text)) return false;
    if (!read_code(args, "serial", false, &out->serial, text)) return false;
    if (!read_code(args, "fiscal_memory", true, &out->memory, text)) return false;
    return read_days(args, out, text);
}
