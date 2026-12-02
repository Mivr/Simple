#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/args/args.h"

enum { ARENA_BYTES = 262144, TEXT_BYTES = 4096, TAIL_BYTES = 8192, HEADER_BYTES = 3, SEED_COUNT = 12, NAMES = 4 };

static _Alignas(64) unsigned char arena_storage[ARENA_BYTES];
static char text_storage[TEXT_BYTES];
static char shown_storage[TEXT_BYTES];
static char tail_storage[TAIL_BYTES];

static const char *const seeds[SEED_COUNT] = {
    "{}",
    "{\"\":1}",
    "{\"a\\u0001b\\u007f\":null}",
    "{\"person\":1,\"person\":2}",
    "{\"person\":null,\"name\":\"x\"}",
    "{\"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk\xd0\xb6\xd0\xb6\":1}",
    "{\"a\\nb\\u0000c\":true}",
    "{\"person\":4294967296,\"limit\":-0,\"name\":\"\\u0000\"}",
    "{\"lines\":[{\"amount\":1,\"note\":2},{\"x\":3}]}",
    "{\"person\":\"2\",\"limit\":1.5,\"flag\":\"yes\"}",
    "{\"\xf0\x9f\x98\x80\":[],\"name\":{}}",
    "[1]",
};

static const char *const names[NAMES] = {"person", "name", "limit", "flag"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool has_byte(core_str_t text, size_t from, unsigned char low, unsigned char high) {
    for (size_t index = from; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte >= low && byte <= high) return true;
    }
    return false;
}

static bool is_prefix_of(core_str_t written, core_str_t value) {
    return written.len <= value.len && (written.len == 0 || memcmp(written.ptr, value.ptr, written.len) == 0);
}

static void check_rule(core_str_t written, core_str_t value, uint8_t echo) {
    switch (echo) {
    case ARGS_ECHO_RAW:
    case ARGS_ECHO_KEEP_CONTROL: require(is_prefix_of(written, value)); break;
    case ARGS_ECHO_QUESTION:
    case ARGS_ECHO_MARK_CUT: require(!has_byte(written, 0, 0, 0x1F) && !has_byte(written, 0, 0x7F, 0x7F)); break;
    case ARGS_ECHO_SPACE_DASH: require(!has_byte(written, 0, 0, 0x1F) && written.len > 0); break;
    default: require(written.len == 0); break;
    }
}

static void check_shown(core_str_t value, uint8_t echo) {
    core_buf_t shown;
    core_str_t written;
    require(core_buf_init(&shown, shown_storage, sizeof shown_storage));
    args_put_shown(&shown, value, echo);
    written = core_buf_str(&shown);
    require(!core_buf_overflow(&shown) && written.len <= ARGS_SHOWN_MAX + 3);
    check_rule(written, value, echo);
}

static bool listed(core_str_t key, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        if (core_str_eq(key, core_str_from_cstr(names[index]))) return true;
    }
    return false;
}

static bool every_key_listed(const json_value_t *root, uint8_t count) {
    for (size_t index = 0; index < json_len(root); index++) {
        if (!listed(json_key_at(root, index), count)) return false;
    }
    return true;
}

static void check_keys(args_reader *reader, uint8_t count, uint8_t echo) {
    args_keys keys = {.names = names, .count = count, .echo = echo, .before = "<", .after = ">"};
    bool known = args_known(reader, &keys);
    core_str_t text = core_buf_str(reader->text);
    require(known == every_key_listed(reader->root, count));
    require(known != args_failing(reader));
    if (known) require(text.len == 0);
    if (!known) require(text.len >= 2 && text.ptr[0] == '<' && text.ptr[text.len - 1] == '>');
    if (!known) require(text.len <= ARGS_SHOWN_MAX + 5);
}

static void check_presence(args_reader *reader, uint8_t choice) {
    args_field field = {.name = names[choice % NAMES], .wrong = "w", .low = 1, .high = 50};
    const json_value_t *value = NULL;
    uint64_t whole = 0;
    int64_t signed_whole = 0;
    bool flag = false;
    core_str_t string = {NULL, 0};
    bool given = args_value(reader, field.name) != NULL;
    if (choice & 4) field.missing = "m";
    require((args_presence(reader, &field, &value) == ARGS_GIVEN) == given);
    if (!args_failing(reader)) (void)args_u64(reader, &field, &whole);
    if (!args_failing(reader)) (void)args_i64(reader, &field, &signed_whole);
    (void)args_bool(reader, &field, &flag);
    (void)args_string(reader, &field, &string);
    if (whole != 0) require(whole >= 1 && whole <= 50);
    if (signed_whole != 0) require(signed_whole >= 1 && signed_whole <= 50);
}

static void check_tail(core_str_t tail, uint8_t choice) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    require(core_arena_init(&arena, arena_storage, sizeof arena_storage));
    require(core_buf_init(&text, text_storage, sizeof text_storage));
    if (!args_open(&reader, &arena, tail, &text)) {
        require(args_failing(&reader) && core_buf_len(&text) == 0);
        return;
    }
    require(json_type(reader.root) == JSON_OBJECT);
    if (choice & 1) check_presence(&reader, choice >> 1);
    if (!args_failing(&reader)) check_keys(&reader, (uint8_t)(choice % (NAMES + 1)), (uint8_t)(choice % 7));
    for (size_t index = 0; index < json_len(reader.root); index++) {
        check_shown(json_key_at(reader.root, index), (uint8_t)(choice % 7));
    }
}

static core_str_t seeded(const uint8_t *data, size_t size) {
    const char *seed = seeds[data[1] % SEED_COUNT];
    size_t seed_len = strlen(seed);
    size_t insert_at = data[2] % (seed_len + 1);
    size_t insert = size - HEADER_BYTES;
    if (insert > TAIL_BYTES - seed_len) insert = TAIL_BYTES - seed_len;
    memcpy(tail_storage, seed, insert_at);
    memcpy(tail_storage + insert_at, data + HEADER_BYTES, insert);
    memcpy(tail_storage + insert_at + insert, seed + insert_at, seed_len - insert_at);
    return (core_str_t){tail_storage, seed_len + insert};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw;
    if (size < HEADER_BYTES) return 0;
    raw = (core_str_t){(const char *)data + HEADER_BYTES, size - HEADER_BYTES};
    switch (data[0] % 3) {
    case 0: check_tail(raw, data[1]); break;
    case 1: check_tail(seeded(data, size), (uint8_t)(data[0] / 3)); break;
    default: check_shown(raw, (uint8_t)(data[1] % 7)); break;
    }
    return 0;
}
