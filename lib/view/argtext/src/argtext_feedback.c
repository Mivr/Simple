#include "lib/view/argtext/src/argtext_internal.h"

static const char too_long_unit[] = " bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, "
                                    "most emoji 4); shorten it by at least ";

static bool line_control(char byte, bool multiline) {
    if (multiline && (byte == '\t' || byte == '\n')) return false;
    return argtext_control_byte(byte);
}

static bool has_control(core_str_t text, bool multiline) {
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] != '\r' && line_control(text.ptr[index], multiline)) return true;
    }
    return false;
}

static size_t without_returns(core_str_t text) {
    size_t length = text.len;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == '\r') length--;
    }
    return length;
}

static args_rc refuse_empty(args_reader *reader, const args_field *field) {
    args_fail_named(reader, field->name, " must not be empty");
    return ARGS_FAILED;
}

static args_rc refuse_too_long(args_reader *reader, const args_field *field, size_t length) {
    char storage[ARGTEXT_BUILT_BYTES];
    core_buf_t text;
    uint64_t limit = field->high < 0 ? 0 : (uint64_t)field->high;
    if (!core_buf_init(&text, storage, sizeof storage)) return argtext_broken(reader);
    argtext_put(&text, field->name);
    argtext_put(&text, " is too long: ");
    core_buf_put_u64(&text, length);
    argtext_put(&text, " bytes, the limit is ");
    core_buf_put_u64(&text, limit);
    argtext_put(&text, too_long_unit);
    core_buf_put_u64(&text, (uint64_t)length - limit);
    argtext_put(&text, " bytes");
    return argtext_fail_built(reader, &text);
}

static bool kept_bytes(args_reader *reader, core_str_t trimmed, size_t length, core_str_t *value) {
    char *copy = NULL;
    size_t written = 0;
    if (length == trimmed.len) {
        *value = trimmed;
        return true;
    }
    copy = core_arena_alloc(reader->arena, length, 1);
    if (copy == NULL) return false;
    for (size_t index = 0; index < trimmed.len; index++) {
        if (trimmed.ptr[index] != '\r') copy[written++] = trimmed.ptr[index];
    }
    *value = (core_str_t){copy, length};
    return true;
}

static args_rc feedback_text(args_reader *reader, const args_field *field, core_str_t *value, bool multiline) {
    core_str_t text = {NULL, 0};
    size_t length = 0;
    args_rc presence = argtext_text_member(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    text = core_str_trim(text);
    if (has_control(text, multiline)) return argtext_refuse(reader, field);
    length = without_returns(text);
    if (field->low > 0 && length == 0) return refuse_empty(reader, field);
    if (field->high < 0 || (uint64_t)length > (uint64_t)field->high) return refuse_too_long(reader, field, length);
    if (!kept_bytes(reader, text, length, value)) return argtext_broken(reader);
    return ARGS_GIVEN;
}

args_rc argtext_feedback_line(args_reader *reader, const args_field *field, core_str_t *value) {
    return feedback_text(reader, field, value, false);
}

args_rc argtext_feedback_lines(args_reader *reader, const args_field *field, core_str_t *value) {
    return feedback_text(reader, field, value, true);
}
