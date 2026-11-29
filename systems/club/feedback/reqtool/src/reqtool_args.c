#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

enum { DELETE_BYTE = 0x7F, FIRST_PRINTABLE = 0x20 };

const reqtool_text_rule_t reqtool_title_rule = {"title", REQUESTS_TITLE_MAX, false, true};
const reqtool_text_rule_t reqtool_body_rule = {"body", REQUESTS_BODY_MAX, true, false};
const reqtool_text_rule_t reqtool_comment_rule = {"text", REQUESTS_COMMENT_MAX, true, true};
const reqtool_text_rule_t reqtool_note_rule = {"note", REQUESTS_NOTE_MAX, false, false};

bool reqtool_args_object(const reqtool_run_t *run, const json_value_t *args, bool has_required) {
    if (args == NULL && !has_required) return true;
    if (json_type(args) == JSON_OBJECT) return true;
    return reqtool_fail(run, "arguments must be an object");
}

static bool known(const reqtool_keys_t *keys, core_str_t key) {
    size_t at;
    for (at = 0; at < keys->n_names; at++) {
        if (core_str_eq(key, core_str_from_cstr(keys->names[at]))) return true;
    }
    return false;
}

static void put_key(core_buf_t *text, core_str_t key) {
    core_str_t shown = reqtool_utf8_cut(key, REQTOOL_KEY_SHOWN);
    size_t at;
    for (at = 0; at < shown.len; at++) {
        unsigned char byte = (unsigned char)shown.ptr[at];
        core_buf_put_char(text, byte < FIRST_PRINTABLE || byte == DELETE_BYTE ? '?' : shown.ptr[at]);
    }
    if (shown.len < key.len) reqtool_put(text, "...");
}

bool reqtool_args_known(const reqtool_run_t *run, const json_value_t *args, const reqtool_keys_t *keys) {
    size_t at;
    for (at = 0; at < json_len(args); at++) {
        core_str_t key = json_key_at(args, at);
        if (known(keys, key)) continue;
        reqtool_put(run->text, "unknown argument ");
        put_key(run->text, key);
        reqtool_put(run->text, "; the arguments are ");
        return reqtool_fail(run, keys->list);
    }
    return true;
}

bool reqtool_given(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name)) != NULL;
}

static bool control_byte(unsigned char byte, bool multiline) {
    if (multiline && (byte == '\t' || byte == '\n')) return false;
    return byte < FIRST_PRINTABLE || byte == DELETE_BYTE;
}

static bool has_control(core_str_t text, bool multiline) {
    size_t at;
    for (at = 0; at < text.len; at++) {
        if (text.ptr[at] != '\r' && control_byte((unsigned char)text.ptr[at], multiline)) return true;
    }
    return false;
}

static size_t without_cr(core_str_t text) {
    size_t at, len = text.len;
    for (at = 0; at < text.len; at++) {
        if (text.ptr[at] == '\r') len--;
    }
    return len;
}

static bool too_long(const reqtool_run_t *run, const reqtool_text_rule_t *rule, size_t len) {
    reqtool_put(run->text, rule->name);
    reqtool_put(run->text, " is too long: ");
    reqtool_put_number(run->text, len);
    reqtool_put(run->text, " bytes, the limit is ");
    reqtool_put_number(run->text, rule->max);
    reqtool_put(run->text, " bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most "
                           "emoji 4); shorten it by at least ");
    reqtool_put_number(run->text, len - rule->max);
    return reqtool_fail(run, " bytes");
}

static bool judge_text(const reqtool_run_t *run, const reqtool_text_rule_t *rule, const reqtool_text_t *text) {
    if (has_control(text->trimmed, rule->multiline)) {
        return reqtool_fail_arg(run, rule->name,
                                rule->multiline ? " may contain line breaks and tabs but no other control characters"
                                                : " must be one line without control characters");
    }
    if (rule->needs_text && text->len == 0) return reqtool_fail_arg(run, rule->name, " must not be empty");
    if (text->len > rule->max) return too_long(run, rule, text->len);
    return true;
}

bool reqtool_arg_text(const reqtool_run_t *run, const json_value_t *args, const reqtool_text_rule_t *rule,
                      bool required, reqtool_text_t *out) {
    const json_value_t *value = json_obj_get(args, core_str_from_cstr(rule->name));
    core_str_t raw;
    out->given = false;
    out->len = 0;
    out->trimmed = (core_str_t){NULL, 0};
    if (value == NULL && !required) return true;
    if (value == NULL) return reqtool_fail_arg(run, rule->name, " is required");
    if (!json_get_str(value, &raw)) return reqtool_fail_arg(run, rule->name, " must be a string");
    out->given = true;
    out->trimmed = core_str_trim(raw);
    out->len = without_cr(out->trimmed);
    return judge_text(run, rule, out);
}

size_t reqtool_copy_text(const reqtool_text_t *source, char *out, size_t cap) {
    size_t at, written = 0;
    for (at = 0; at < source->trimmed.len && written < cap; at++) {
        if (source->trimmed.ptr[at] != '\r') out[written++] = source->trimmed.ptr[at];
    }
    return written;
}

bool reqtool_stage(const reqtool_run_t *run, const reqtool_text_t *source, core_str_t *staged) {
    size_t start = core_buf_len(run->text), at;
    *staged = (core_str_t){NULL, 0};
    if (source->len == 0) return true;
    for (at = 0; at < source->trimmed.len; at++) {
        if (source->trimmed.ptr[at] != '\r') core_buf_put_char(run->text, source->trimmed.ptr[at]);
    }
    if (core_buf_overflow(run->text)) return false;
    staged->ptr = core_buf_str(run->text).ptr + start;
    staged->len = source->len;
    return true;
}

bool reqtool_signed_in(const reqtool_run_t *run) {
    if (reqtool_caller(run) != 0) return true;
    return reqtool_fail(run, "Refused: you are not signed in as a person; nothing was changed.");
}
