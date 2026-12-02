#include <string.h>

#include "lib/view/argpick/src/argpick_internal.h"

static args_rc give(args_ref *value, uint64_t number, core_str_t name, uint8_t by_name) {
    *value = (args_ref){.number = number, .name = name, .by_name = by_name};
    return ARGS_GIVEN;
}

static args_rc give_number(args_ref *value, uint64_t number) {
    return give(value, number, (core_str_t){NULL, 0}, 0);
}

static args_rc give_name(args_ref *value, core_str_t name) {
    return give(value, 0, name, 1);
}

static bool holds_at(core_str_t text) {
    return text.len > 0 && memchr(text.ptr, '@', text.len) != NULL;
}

static args_rc id_or_email(args_reader *reader, const args_field *field, args_ref *value) {
    const json_value_t *member = NULL;
    core_str_t text = {NULL, 0};
    uint64_t number = 0;
    args_rc presence = argpick_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_get_u64(member, &number) && argpick_fits(number, field)) return give_number(value, number);
    if (json_type(member) == JSON_NUMBER) return argpick_refuse(reader, field);
    if (!json_get_str(member, &text)) return argpick_wrong(reader, field);
    if (!holds_at(text)) return argpick_refuse(reader, field);
    return give_name(value, text);
}

args_rc argpick_shift_person(args_reader *reader, const args_field *field, args_ref *value) {
    return id_or_email(reader, field, value);
}

args_rc argpick_labour_person(args_reader *reader, const args_field *field, args_ref *value) {
    return id_or_email(reader, field, value);
}

args_rc argpick_payee(args_reader *reader, const args_field *field, args_ref *value) {
    const json_value_t *member = NULL;
    core_str_t text = {NULL, 0};
    uint64_t number = 0;
    args_rc presence = argpick_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_get_str(member, &text)) return text.len > 0 ? give_name(value, text) : argpick_refuse(reader, field);
    if (json_type(member) != JSON_NUMBER) return argpick_wrong(reader, field);
    if (!argpick_whole(member, ARGPICK_WHOLE_DIGITS, &number) || !argpick_fits(number, field)) {
        return argpick_refuse(reader, field);
    }
    return give_number(value, number);
}

args_rc argpick_account(args_reader *reader, const args_field *field, args_ref *value) {
    core_str_t text = {NULL, 0};
    uint64_t number = 0;
    args_rc presence = argpick_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (text.len == 0 || text.len > ARGPICK_ACCOUNT_TEXT_MAX) return argpick_refuse(reader, field);
    if (!argpick_all_digits(text)) return give_name(value, text);
    if (!argpick_digits(text, ARGPICK_ACCOUNT_TEXT_MAX, UINT32_MAX, &number) || !argpick_fits(number, field)) {
        return argpick_refuse(reader, field);
    }
    return give_number(value, number);
}

static args_rc small_id_or_label(args_reader *reader, const args_field *field, args_ref *value) {
    core_str_t text = {NULL, 0};
    uint64_t number = 0;
    args_rc presence = argpick_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!argpick_digits(text, ARGPICK_SMALL_ID_DIGITS, UINT64_MAX, &number) || number == 0) {
        return give_name(value, text);
    }
    if (!argpick_fits(number, field)) return argpick_refuse(reader, field);
    return give_number(value, number);
}

args_rc argpick_close_account(args_reader *reader, const args_field *field, args_ref *value) {
    return small_id_or_label(reader, field, value);
}

args_rc argpick_device(args_reader *reader, const args_field *field, args_ref *value) {
    return small_id_or_label(reader, field, value);
}

static uint64_t category_number(core_str_t text) {
    core_str_t prefix = core_str_from_cstr("new-");
    uint64_t number = 0;
    if (!core_str_starts_with(text, prefix)) {
        return argpick_digits(text, ARGPICK_CATEGORY_DIGITS, UINT32_MAX, &number) ? number : 0;
    }
    text = (core_str_t){text.ptr + prefix.len, text.len - prefix.len};
    if (text.len > 1 && text.ptr[0] == '0') return 0;
    if (!argpick_digits(text, ARGPICK_CATEGORY_DIGITS, UINT32_MAX, &number)) return 0;
    return ARGPICK_CATEGORY_KEY + number;
}

args_rc argpick_category(args_reader *reader, const args_field *field, args_ref *value) {
    core_str_t text = {NULL, 0};
    args_rc presence = argpick_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    return give(value, category_number(text), text, 1);
}

args_rc argpick_position(args_reader *reader, const args_field *field, args_ref *value) {
    core_str_t text = {NULL, 0};
    args_rc presence = argpick_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (text.len == 0) return argpick_refuse(reader, field);
    return give_name(value, text);
}

args_rc argpick_brand(args_reader *reader, const args_field *field, args_ref *value) {
    core_str_t text = {NULL, 0};
    args_rc presence = argpick_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    return give_name(value, text);
}
