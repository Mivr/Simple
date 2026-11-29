#include "systems/club/people/peopletool/src/peopletool_impl.h"

static const char message_unavailable[] = "the list of people is not available";
static const char message_not_object[] = "arguments must be an object";

static const json_value_t *member(const json_value_t *args, const char *key) {
    if (args == NULL) return NULL;
    return json_obj_get(args, core_str_from_cstr(key));
}

static bool key_is_known(const peopletool_keys_t *keys, core_str_t key) {
    size_t i;
    for (i = 0; i < keys->n_names; i++) {
        if (core_str_eq(key, core_str_from_cstr(keys->names[i]))) return true;
    }
    return false;
}

static bool keys_are_known(const json_value_t *args, const peopletool_keys_t *keys) {
    size_t i;
    for (i = 0; i < json_len(args); i++) {
        if (!key_is_known(keys, json_key_at(args, i))) return false;
    }
    return true;
}

bool peopletool_fail(const peopletool_call_t *call, const char *message) {
    peopletool_put(call->text, message);
    *call->is_error = true;
    return false;
}

bool peopletool_finish(const peopletool_call_t *call) {
    return !core_buf_overflow(call->text);
}

bool peopletool_open(peopletool_call_t *call, void *ctx, const json_value_t *args, const peopletool_keys_t *keys,
                     core_buf_t *text, bool *is_error) {
    peopletool_ctx_t *tool = ctx;
    call->text = text;
    call->is_error = is_error;
    call->env = tool == NULL ? NULL : &tool->env;
    call->slice = club_slice(call->env, CLUB_SLICE_PEOPLE);
    *is_error = false;
    if (call->slice == NULL) return peopletool_fail(call, message_unavailable);
    if (args == NULL) return true;
    if (json_type(args) != JSON_OBJECT) return peopletool_fail(call, message_not_object);
    if (!keys_are_known(args, keys)) return peopletool_fail(call, keys->unknown);
    return true;
}

static bool fail_name_length(const peopletool_call_t *call) {
    peopletool_put(call->text, "name must be 1 to ");
    core_buf_put_u64(call->text, PEOPLE_NAME_BYTES);
    peopletool_put(call->text, " bytes (about ");
    core_buf_put_u64(call->text, PEOPLE_NAME_BYTES / 2);
    peopletool_put(call->text, " Cyrillic letters)");
    *call->is_error = true;
    return false;
}

static bool fail_email_length(const peopletool_call_t *call) {
    peopletool_put(call->text, "email must be at most ");
    core_buf_put_u64(call->text, PEOPLE_EMAIL_BYTES);
    peopletool_put(call->text, " bytes");
    *call->is_error = true;
    return false;
}

static bool fail_person(const peopletool_call_t *call) {
    peopletool_put(call->text, "person must be an integer from 1 to ");
    core_buf_put_u64(call->text, UINT32_MAX);
    *call->is_error = true;
    return false;
}

bool peopletool_read_name(const peopletool_call_t *call, const json_value_t *args, bool required,
                          peopletool_value_t *name) {
    const json_value_t *v = member(args, "name");
    name->given = v != NULL;
    name->value = core_str_from_cstr("");
    if (v == NULL) return !required || peopletool_fail(call, "name is required");
    if (!json_get_str(v, &name->value)) return peopletool_fail(call, "name must be a string");
    name->value = core_str_trim(name->value);
    if (name->value.len == 0 || name->value.len > PEOPLE_NAME_BYTES) return fail_name_length(call);
    if (!people_name_ok(name->value)) {
        return peopletool_fail(call, "name must be valid UTF-8 without control characters");
    }
    return true;
}

bool peopletool_read_email(const peopletool_call_t *call, const json_value_t *args, peopletool_value_t *email) {
    const json_value_t *v = member(args, "email");
    email->given = v != NULL;
    email->value = core_str_from_cstr("");
    if (v == NULL) return true;
    if (!json_get_str(v, &email->value)) return peopletool_fail(call, "email must be a string");
    email->value = core_str_trim(email->value);
    if (email->value.len > PEOPLE_EMAIL_BYTES) return fail_email_length(call);
    if (email->value.len > 0 && !people_email_ok(email->value)) {
        return peopletool_fail(call,
                               "email must look like name@example.com: printable ASCII, no spaces, exactly one @");
    }
    return true;
}

bool peopletool_read_person(const peopletool_call_t *call, const json_value_t *args, uint32_t *person) {
    const json_value_t *v = member(args, "person");
    uint64_t n = 0;
    if (v == NULL) return peopletool_fail(call, "person is required");
    if (!json_get_u64(v, &n) || n < 1 || n > UINT32_MAX) return fail_person(call);
    *person = (uint32_t)n;
    return true;
}

bool peopletool_read_include_removed(const peopletool_call_t *call, const json_value_t *args, bool *include_removed) {
    const json_value_t *v = member(args, "include_removed");
    *include_removed = false;
    if (v == NULL) return true;
    if (!json_get_bool(v, include_removed)) return peopletool_fail(call, "include_removed must be true or false");
    return true;
}
