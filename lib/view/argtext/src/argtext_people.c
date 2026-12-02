#include "lib/view/argtext/src/argtext_internal.h"

enum { EMAIL_LAST_BYTE = 0x7E, CYRILLIC_LETTER_BYTES = 2 };

static bool ends_without_space(core_str_t text) {
    return text.ptr[0] != ' ' && text.ptr[text.len - 1] != ' ';
}

static args_rc refuse_name_length(args_reader *reader, const args_field *field) {
    char storage[ARGTEXT_BUILT_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, storage, sizeof storage)) return argtext_broken(reader);
    argtext_put(&text, field->name);
    argtext_put(&text, " must be 1 to ");
    core_buf_put_u64(&text, ARGTEXT_PERSON_NAME_MAX);
    argtext_put(&text, " bytes (about ");
    core_buf_put_u64(&text, ARGTEXT_PERSON_NAME_MAX / CYRILLIC_LETTER_BYTES);
    argtext_put(&text, " Cyrillic letters)");
    return argtext_fail_built(reader, &text);
}

static args_rc refuse_email_length(args_reader *reader, const args_field *field) {
    char storage[ARGTEXT_BUILT_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, storage, sizeof storage)) return argtext_broken(reader);
    argtext_put(&text, field->name);
    argtext_put(&text, " must be at most ");
    core_buf_put_u64(&text, ARGTEXT_PERSON_EMAIL_MAX);
    argtext_put(&text, " bytes");
    return argtext_fail_built(reader, &text);
}

static bool email_shape(core_str_t text) {
    size_t signs = 0;
    if (text.len < ARGTEXT_PERSON_EMAIL_MIN || text.len > ARGTEXT_PERSON_EMAIL_MAX) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte <= ' ' || byte > EMAIL_LAST_BYTE) return false;
        if (byte == '@') signs++;
    }
    return signs == 1 && text.ptr[0] != '@' && text.ptr[text.len - 1] != '@';
}

static bool position_shape(core_str_t text) {
    if (text.len == 0 || text.len > ARGTEXT_POSITION_NAME_MAX) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (argtext_control_byte(text.ptr[index]) || text.ptr[index] == '|') return false;
    }
    return ends_without_space(text);
}

args_rc argtext_person_name(args_reader *reader, const args_field *field, core_str_t *value) {
    core_str_t text = {NULL, 0};
    args_rc presence = argtext_text_member(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    text = core_str_trim(text);
    if (text.len == 0 || text.len > ARGTEXT_PERSON_NAME_MAX) return refuse_name_length(reader, field);
    if (!ends_without_space(text) || !argtext_printable_bytes(text)) return argtext_refuse(reader, field);
    *value = text;
    return ARGS_GIVEN;
}

args_rc argtext_person_email(args_reader *reader, const args_field *field, core_str_t *value) {
    core_str_t text = {NULL, 0};
    args_rc presence = argtext_text_member(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    text = core_str_trim(text);
    if (text.len > ARGTEXT_PERSON_EMAIL_MAX) return refuse_email_length(reader, field);
    if (text.len > 0 && !email_shape(text)) return argtext_refuse(reader, field);
    *value = text;
    return ARGS_GIVEN;
}

args_rc argtext_position_name(args_reader *reader, const args_field *field, core_str_t *value) {
    return argtext_shaped(reader, field, value, position_shape);
}
