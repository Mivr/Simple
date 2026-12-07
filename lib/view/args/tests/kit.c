#include "lib/view/args/tests/kit.h"

#include <string.h>

enum { KIT_ARENA_BYTES = 65536, KIT_TEXT_BYTES = 4096, KIT_PIECE_BYTES = 1024, KIT_PIECES = 32 };

static _Alignas(64) unsigned char kit_arena_storage[KIT_ARENA_BYTES];
static char kit_text_storage[KIT_TEXT_BYTES];
static char kit_pieces[KIT_PIECES][KIT_PIECE_BYTES];
static size_t kit_next_piece;
static core_arena_t kit_arena;
static core_buf_t kit_buffer;
static args_reader kit_reader;

static char *kit_piece(void) {
    char *piece = kit_pieces[kit_next_piece % KIT_PIECES];
    kit_next_piece++;
    piece[0] = '\0';
    return piece;
}

args_reader *args_kit_open(const char *json) {
    core_str_t tail = core_str_from_cstr(json);
    if (!core_arena_init(&kit_arena, kit_arena_storage, sizeof kit_arena_storage)) return NULL;
    if (!core_buf_init(&kit_buffer, kit_text_storage, sizeof kit_text_storage)) return NULL;
    if (!args_open(&kit_reader, &kit_arena, tail, &kit_buffer)) return NULL;
    return &kit_reader;
}

const char *args_kit_text(void) {
    return core_buf_cstr(&kit_buffer);
}

const char *kit_unknown(const char *json, const args_keys *keys) {
    args_reader *reader = args_kit_open(json);
    if (reader == NULL) return "kit: the arguments did not open";
    if (args_known(reader, keys)) return "kit: every key was known";
    if (!args_failing(reader)) return "kit: the reader is not failing";
    return args_kit_text();
}

const char *kit_shown(const char *bytes, size_t len, uint8_t echo) {
    char *piece = kit_piece();
    core_buf_t shown;
    if (!core_buf_init(&shown, piece, KIT_PIECE_BYTES)) return NULL;
    args_put_shown(&shown, (core_str_t){bytes, len}, echo);
    if (core_buf_overflow(&shown)) return NULL;
    return piece;
}

const char *kit_repeat(const char *piece_text, size_t times) {
    char *piece = kit_piece();
    size_t piece_len = strlen(piece_text);
    if (piece_len * times >= KIT_PIECE_BYTES) return NULL;
    for (size_t index = 0; index < times; index++) memcpy(piece + index * piece_len, piece_text, piece_len);
    piece[piece_len * times] = '\0';
    return piece;
}

const char *kit_join(const char *first, const char *second) {
    char *piece = kit_piece();
    size_t first_len = strlen(first);
    size_t second_len = strlen(second);
    if (first_len + second_len >= KIT_PIECE_BYTES) return NULL;
    memcpy(piece, first, first_len);
    memcpy(piece + first_len, second, second_len + 1);
    return piece;
}

const char *kit_object(const char *key, const char *value) {
    return kit_join(kit_join(kit_join("{\"", key), "\":"), kit_join(value, "}"));
}
