#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootsetup/rootsetup.h"

enum { PORT_DIGITS = 5, DECIMAL = 10, DIGIT_ZERO = '0', DIGIT_NINE = '9' };

static core_str_t word_of(const char *word) {
    size_t len = 0;
    while (len <= ROOT_WORD_MAX && word[len] != '\0') len++;
    return (core_str_t){word, len};
}

static bool same(core_str_t word, const char *text) {
    return core_str_eq(word, core_str_from_cstr(text));
}

static bool usable(core_str_t value) {
    return value.len > 0 && value.len <= ROOT_WORD_MAX;
}

static bool port_of(core_str_t text, uint16_t *port) {
    uint32_t value = 0;
    if (text.len == 0 || text.len > PORT_DIGITS) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char digit = (unsigned char)text.ptr[index];
        if (digit < DIGIT_ZERO || digit > DIGIT_NINE) return false;
        value = value * DECIMAL + (uint32_t)(digit - DIGIT_ZERO);
    }
    if (value == 0 || value > UINT16_MAX) return false;
    *port = value & UINT16_MAX;
    return true;
}

static bool add_origin(root_args *args, core_str_t value) {
    if (args->origin_count >= ROOT_ORIGINS) return false;
    args->origins[args->origin_count] = value;
    args->origin_count++;
    return true;
}

static bool take_option(root_args *args, core_str_t option, core_str_t value) {
    if (!usable(value)) return false;
    if (same(option, "--dir") && args->dir == NULL) {
        args->dir = value.ptr;
        return true;
    }
    if (same(option, "--port") && args->port == 0) return port_of(value, &args->port);
    if (same(option, "--credentials") && args->credentials.ptr == NULL) {
        args->credentials = value;
        return true;
    }
    return same(option, "--origin") && add_origin(args, value);
}

static bool take_all(root_args *args, const root_words *words) {
    for (int32_t index = 2; index < words->count; index += 2) {
        core_str_t option;
        if (words->words[index] == NULL || index + 1 >= words->count || words->words[index + 1] == NULL) return false;
        option = word_of(words->words[index]);
        if (option.len == 0 || option.ptr[0] != '-') return false;
        if (!take_option(args, option, word_of(words->words[index + 1]))) return false;
    }
    return args->dir != NULL && args->port != 0;
}

bool root_args_parse(const root_words *words, root_args *args) {
    memset(args, 0, sizeof *args);
    if (words == NULL || words->words == NULL || words->count < 2 || words->words[1] == NULL) return false;
    if (!same(word_of(words->words[1]), "serve")) return false;
    if (take_all(args, words)) return true;
    memset(args, 0, sizeof *args);
    return false;
}
