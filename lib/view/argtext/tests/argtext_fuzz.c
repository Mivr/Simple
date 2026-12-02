#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/argtext/argtext.h"

enum { ARENA_BYTES = 262144, TEXT_BYTES = 4096, TAIL_BYTES = 8192, HEADER_BYTES = 3, SEED_COUNT = 10,
       TEXT_READERS = 11, NUMBER_READERS = 2, TEXT_LIMIT = 600 };

typedef args_rc (*text_reader)(args_reader *reader, const args_field *field, core_str_t *value);
typedef args_rc (*number_reader)(args_reader *reader, const args_field *field, uint64_t *value);

static _Alignas(64) unsigned char arena_storage[ARENA_BYTES];
static char text_storage[TEXT_BYTES];
static char tail_storage[TAIL_BYTES];

static const text_reader text_readers[TEXT_READERS] = {
    argtext_printable,   argtext_feedback_line, argtext_feedback_lines, argtext_bytes,
    argtext_person_name, argtext_person_email,  argtext_position_name,  argtext_wallet_id,
    argtext_bank_ref,    argtext_language,      argtext_drive_id};
static const number_reader number_readers[NUMBER_READERS] = {argtext_request_id, argtext_product_id};

static const char *const seeds[SEED_COUNT] = {
    "{\"v\":\"R-12\"}",
    "{\"v\":\" a\\r\\nb\\t \"}",
    "{\"v\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}",
    "{\"v\":\"new-231\"}",
    "{\"v\":\"6f1c2d3e4a5b4c6d8e7f0a1b2c3d4e5f\"}",
    "{\"v\":4294967295}",
    "{\"v\":\"a@b.c\"}",
    "{\"v\":\"\\u0000\\u007f\\u00e9\"}",
    "{\"v\":null}",
    "{\"v\":\"en\"}",
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_result(const args_reader *reader, args_rc result, bool before_failing) {
    require(result == ARGS_GIVEN || result == ARGS_ABSENT || result == ARGS_FAILED);
    require((result == ARGS_FAILED) == args_failing(reader));
    if (before_failing) require(result == ARGS_FAILED);
    if (result != ARGS_FAILED) require(core_buf_len(reader->text) == 0);
}

static void check_text_reader(args_reader *reader, const args_field *field, uint8_t choice) {
    core_str_t value = {NULL, 0};
    bool before_failing = args_failing(reader);
    args_rc result = text_readers[choice % TEXT_READERS](reader, field, &value);
    check_result(reader, result, before_failing);
    if (result == ARGS_ABSENT) require(value.ptr == NULL && value.len == 0);
    if (result == ARGS_GIVEN && choice % TEXT_READERS <= 3) require(value.len <= (uint64_t)field->high);
    if (result == ARGS_GIVEN && value.len > 0) require(value.ptr != NULL);
}

static void check_number_reader(args_reader *reader, const args_field *field, uint8_t choice) {
    uint64_t value = 0;
    bool before_failing = args_failing(reader);
    args_rc result = number_readers[choice % NUMBER_READERS](reader, field, &value);
    check_result(reader, result, before_failing);
    if (result == ARGS_GIVEN) require((value & (ARGTEXT_PRODUCT_KEY - 1)) >= 1 && value < 2 * ARGTEXT_PRODUCT_KEY);
}

static void check_uuid_reader(args_reader *reader, const args_field *field) {
    uint8_t value[ARGTEXT_UUID_BYTES] = {0};
    bool before_failing = args_failing(reader);
    check_result(reader, argtext_uuid(reader, field, value), before_failing);
}

static void check_tail(core_str_t tail, uint8_t choice) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    args_field field = {.name = "v", .wrong = "w", .bad = choice & 1 ? "b" : NULL, .low = choice & 2 ? 1 : 0,
                        .high = 40 + (choice >> 2)};
    require(core_arena_init(&arena, arena_storage, sizeof arena_storage));
    require(core_buf_init(&text, text_storage, sizeof text_storage));
    if (!args_open(&reader, &arena, tail, &text)) return;
    if (choice & 4) field.missing = "m";
    for (uint8_t round = 0; round < 3; round++) {
        uint8_t pick = (uint8_t)(choice + round * 5);
        if (pick % 4 == 0) check_uuid_reader(&reader, &field);
        if (pick % 4 == 1) check_number_reader(&reader, &field, pick);
        if (pick % 4 >= 2) check_text_reader(&reader, &field, pick);
    }
    require(core_buf_len(&text) < TEXT_LIMIT);
}

static core_str_t seeded(const uint8_t *data, size_t size) {
    const char *seed = seeds[data[1] % SEED_COUNT];
    size_t seed_len = strlen(seed);
    size_t place = data[2] % (seed_len + 1);
    size_t insert = size - HEADER_BYTES;
    if (insert > TAIL_BYTES - seed_len) insert = TAIL_BYTES - seed_len;
    memcpy(tail_storage, seed, place);
    memcpy(tail_storage + place, data + HEADER_BYTES, insert);
    memcpy(tail_storage + place + insert, seed + place, seed_len - place);
    return (core_str_t){tail_storage, seed_len + insert};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw;
    if (size < HEADER_BYTES) return 0;
    raw = (core_str_t){(const char *)data + HEADER_BYTES, size - HEADER_BYTES};
    switch (data[0] % 3) {
    case 0: check_tail(raw, data[1]); break;
    case 1: check_tail(seeded(data, size), (uint8_t)(data[0] / 3)); break;
    default: (void)argtext_wallet_id_valid(raw); break;
    }
    return 0;
}
