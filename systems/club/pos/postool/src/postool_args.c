#include <string.h>

#include "systems/club/pos/postool/src/postool_internal.h"

enum { DIGITS_MAX = 10 };

static bool refuse(core_buf_t *text, const char *message) {
    core_buf_put_str(text, core_str_from_cstr(message));
    return false;
}

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static bool refuse_name(core_buf_t *text) {
    put_words(text, "name must be 1 to ");
    core_buf_put_u64(text, POS_NAME_BYTES);
    put_words(text, " bytes of text (about ");
    core_buf_put_u64(text, POS_NAME_BYTES / 2);
    put_words(text, " Cyrillic or ");
    core_buf_put_u64(text, POS_NAME_BYTES);
    put_words(text, " Latin letters) without control characters");
    return false;
}

static bool refuse_search(core_buf_t *text) {
    put_words(text, "search must be 1 to ");
    core_buf_put_u64(text, POS_NAME_BYTES);
    put_words(text, " bytes of text");
    return false;
}

bool postool_digits(core_str_t digits, uint32_t *number) {
    uint64_t value = 0;
    size_t index;
    if (digits.len == 0 || digits.len > DIGITS_MAX) return false;
    for (index = 0; index < digits.len; index++) {
        char digit = digits.ptr[index];
        if (digit < '0' || digit > '9') return false;
        value = value * 10u + (uint64_t)(digit - '0');
    }
    if (value > UINT32_MAX) return false;
    *number = (uint32_t)value;
    return true;
}

static bool known_name(const postool_spec_t *spec, core_str_t key) {
    size_t index;
    for (index = 0; index < spec->n_args; index++) {
        if (core_str_eq(key, core_str_from_cstr(spec->args[index].name))) return true;
    }
    return false;
}

static void put_names(core_buf_t *text, const postool_spec_t *spec) {
    size_t index;
    for (index = 0; index < spec->n_args; index++) {
        if (index > 0) core_buf_put_str(text, core_str_from_cstr(index + 1 == spec->n_args ? " and " : ", "));
        core_buf_put_str(text, core_str_from_cstr(spec->args[index].name));
    }
}

static bool unknown_argument(const postool_spec_t *spec, core_buf_t *text) {
    if (spec->n_args == 0) return refuse(text, "unknown argument; this tool takes no arguments");
    put_words(text, "unknown argument; the arguments are ");
    put_names(text, spec);
    return false;
}

static bool all_known(const postool_spec_t *spec, const json_value_t *args) {
    size_t index;
    for (index = 0; index < json_len(args); index++) {
        if (!known_name(spec, json_key_at(args, index))) return false;
    }
    return true;
}

static bool parse_one(const postool_arg_t *arg, const json_value_t *args, postool_args_t *out, core_buf_t *text) {
    const json_value_t *value = json_obj_get(args, core_str_from_cstr(arg->name));
    if (value != NULL) return arg->parse(value, out, text);
    if (!arg->required) return true;
    put_words(text, arg->name);
    put_words(text, " is required");
    return false;
}

bool postool_parse(const postool_spec_t *spec, const json_value_t *args, postool_args_t *out, core_buf_t *text) {
    size_t index;
    memset(out, 0, sizeof *out);
    if (args != NULL && json_type(args) != JSON_OBJECT) return refuse(text, "arguments must be an object");
    if (args != NULL && !all_known(spec, args)) return unknown_argument(spec, text);
    for (index = 0; index < spec->n_args; index++) {
        if (!parse_one(&spec->args[index], args, out, text)) return false;
    }
    return true;
}

static bool product_text(core_str_t value, postool_args_t *args) {
    core_str_t prefix = core_str_from_cstr("new-");
    if (core_str_starts_with(value, prefix)) {
        value.ptr += prefix.len;
        value.len -= prefix.len;
        args->product_is_key = true;
    }
    if (value.len > 1 && value.ptr[0] == '0') return false;
    return postool_digits(value, &args->product_number) && args->product_number != 0;
}

bool postool_parse_product_id(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    core_str_t written;
    uint64_t number = 0;
    bool ok = false;
    if (json_get_str(value, &written)) {
        ok = product_text(written, args);
    } else if (json_get_u64(value, &number) && number >= 1 && number <= UINT32_MAX) {
        args->product_number = (uint32_t)number;
        ok = true;
    }
    if (!ok) return refuse(text, "product_id must be an id from list_products, for example 17 or new-231");
    args->has_product = true;
    return true;
}

static bool name_text_ok(core_str_t name) {
    size_t index;
    if (name.len == 0 || name.len > POS_NAME_BYTES) return false;
    for (index = 0; index < name.len; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        if (byte < 0x20 || byte == 0x7F) return false;
    }
    return true;
}

bool postool_parse_name(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    core_str_t name;
    if (!json_get_str(value, &name) || !name_text_ok(core_str_trim(name))) return refuse_name(text);
    args->name = core_str_trim(name);
    args->has_name = true;
    return true;
}

bool postool_parse_category(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    if (!json_get_str(value, &args->category)) return refuse(text, "category must be a string");
    args->has_category = true;
    return true;
}

bool postool_parse_search(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    core_str_t search = {NULL, 0};
    if (!json_get_str(value, &search)) return refuse_search(text);
    search = core_str_trim(search);
    if (search.len == 0 || search.len > POS_NAME_BYTES) return refuse_search(text);
    args->search = search;
    return true;
}

bool postool_parse_include_retired(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    if (!json_get_bool(value, &args->include_retired)) return refuse(text, "include_retired must be true or false");
    return true;
}
