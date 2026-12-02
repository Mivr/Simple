#include "lib/view/argpick/src/argpick_internal.h"

static char lower_ascii(char symbol) {
    return symbol >= 'A' && symbol <= 'Z' ? (char)(symbol - 'A' + 'a') : symbol;
}

static char folded(char symbol) {
    if (symbol == ' ' || symbol == '-') return '_';
    return lower_ascii(symbol);
}

static bool folded_same(core_str_t given, const char *word) {
    core_str_t own = core_str_from_cstr(word);
    if (given.len != own.len) return false;
    for (size_t index = 0; index < own.len; index++) {
        if (folded(given.ptr[index]) != own.ptr[index]) return false;
    }
    return true;
}

static bool ascii_same(core_str_t given, const char *word) {
    core_str_t own = core_str_from_cstr(word);
    if (given.len != own.len) return false;
    for (size_t index = 0; index < own.len; index++) {
        if (lower_ascii(given.ptr[index]) != lower_ascii(own.ptr[index])) return false;
    }
    return true;
}

static void put_words(core_buf_t *text, const args_keys *words) {
    bool first = true;
    for (uint8_t index = 0; index < words->count; index++) {
        if (words->names[index] == NULL) continue;
        if (!first) argpick_put(text, ", ");
        argpick_put(text, words->names[index]);
        first = false;
    }
}

static void refuse_word(args_reader *reader, const args_field *field, const argpick_choice *value, core_str_t given) {
    argpick_tell_unknown(reader, field, value->words, given);
    if (value->words->before == NULL || value->closing == NULL || value->words->names == NULL) return;
    put_words(reader->text, value->words);
    argpick_put(reader->text, value->closing);
}

static args_rc choose(args_reader *reader, const args_field *field, argpick_choice *value, argpick_same same) {
    core_str_t text = {NULL, 0};
    uint8_t index = 0;
    args_rc presence = ARGS_FAILED;
    if (value != NULL && value->words == NULL) return argpick_broken(reader);
    presence = argpick_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!argpick_find(value->words, text, same, &index)) {
        refuse_word(reader, field, value, text);
        return ARGS_FAILED;
    }
    value->choice = index;
    return ARGS_GIVEN;
}

args_rc argpick_folded_word(args_reader *reader, const args_field *field, argpick_choice *value) {
    return choose(reader, field, value, folded_same);
}

args_rc argpick_ascii_word(args_reader *reader, const args_field *field, argpick_choice *value) {
    return choose(reader, field, value, ascii_same);
}

args_rc argpick_exact_word(args_reader *reader, const args_field *field, argpick_choice *value) {
    return choose(reader, field, value, argpick_exact);
}
