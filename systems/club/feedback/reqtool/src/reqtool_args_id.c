#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static bool digits_value(core_str_t digits, uint32_t *id) {
    uint64_t value = 0;
    size_t at;
    if (digits.len == 0) return false;
    for (at = 0; at < digits.len; at++) {
        char digit = digits.ptr[at];
        if (digit < '0' || digit > '9') return false;
        value = value * 10 + (uint64_t)(digit - '0');
        if (value > UINT32_MAX) return false;
    }
    if (value == 0) return false;
    *id = (uint32_t)value;
    return true;
}

static bool id_from_text(core_str_t text, uint32_t *id) {
    core_str_t digits = core_str_trim(text);
    if (digits.len >= 2 && (digits.ptr[0] == 'R' || digits.ptr[0] == 'r') && digits.ptr[1] == '-') {
        digits.ptr += 2;
        digits.len -= 2;
    }
    return digits_value(digits, id);
}

static bool id_from_value(const json_value_t *value, uint32_t *id) {
    core_str_t text;
    uint64_t number;
    if (json_get_str(value, &text)) return id_from_text(text, id);
    if (!json_get_u64(value, &number) || number == 0 || number > UINT32_MAX) return false;
    *id = (uint32_t)number;
    return true;
}

static bool no_such_request(const reqtool_run_t *run, const char *name, uint32_t id) {
    reqtool_put(run->text, name);
    reqtool_put(run->text, ": there is no request ");
    reqtool_put_id(run->text, id);
    return reqtool_fail(run, "");
}

bool reqtool_arg_request(const reqtool_run_t *run, const json_value_t *args, const char *name, bool required,
                         uint32_t *id) {
    const json_value_t *value = json_obj_get(args, core_str_from_cstr(name));
    *id = 0;
    if (value == NULL && !required) return true;
    if (value == NULL) return reqtool_fail_arg(run, name, " is required");
    if (!id_from_value(value, id)) return reqtool_fail_arg(run, name, " must be a request id such as R-12");
    if (requests_get(run->ctx->requests, *id) != NULL) return true;
    return no_such_request(run, name, *id);
}

static bool out_of_range(const reqtool_run_t *run, const char *name, int64_t lowest, int64_t highest) {
    reqtool_put(run->text, name);
    reqtool_put(run->text, " must be an integer from ");
    reqtool_put_number(run->text, (uint64_t)lowest);
    reqtool_put(run->text, " to ");
    reqtool_put_number(run->text, (uint64_t)highest);
    return reqtool_fail(run, "");
}

bool reqtool_arg_range(const reqtool_run_t *run, const json_value_t *args, const char *name, int64_t lowest,
                       int64_t highest, int64_t *value) {
    const json_value_t *given = json_obj_get(args, core_str_from_cstr(name));
    int64_t number;
    if (given == NULL) return true;
    if (json_get_i64(given, &number) && number >= lowest && number <= highest) {
        *value = number;
        return true;
    }
    return out_of_range(run, name, lowest, highest);
}

bool reqtool_arg_bool(const reqtool_run_t *run, const json_value_t *args, const char *name, bool *value) {
    const json_value_t *given = json_obj_get(args, core_str_from_cstr(name));
    if (given == NULL) return true;
    if (json_get_bool(given, value)) return true;
    return reqtool_fail_arg(run, name, " must be true or false");
}
