#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/argnum/argnum.h"

enum { ARENA_BYTES = 262144, TEXT_BYTES = 1024, TAIL_BYTES = 8192, HEADER_BYTES = 3, SEED_COUNT = 10,
       AMOUNT_READERS = 5, SMALL_READERS = 2, LARGEST_SMALL = 9999 };

static const int64_t largest_amount = 99999999999999;

typedef args_rc (*amount_reader)(args_reader *reader, const args_field *field, int64_t *value);
typedef args_rc (*small_reader)(args_reader *reader, const args_field *field, uint16_t *value);

static _Alignas(64) unsigned char arena_storage[ARENA_BYTES];
static char text_storage[TEXT_BYTES];
static char tail_storage[TAIL_BYTES];

static const amount_reader amount_readers[AMOUNT_READERS] = {argnum_euro_7, argnum_euro_9, argnum_amount_12,
                                                             argnum_cents_9, argnum_pos_price};
static const small_reader small_readers[SMALL_READERS] = {argnum_vat_rate, argnum_daily_hours};
static const int64_t lows[4] = {INT64_MIN, 0, 1, -100000000};
static const int64_t highs[4] = {INT64_MAX, 100000000, 2500, 32};

static const char *const seeds[SEED_COUNT] = {
    "{\"v\":1450.50}", "{\"v\":-437.38}", "{\"v\":\"0006.50\"}", "{\"v\":\"25.00\"}", "{\"v\":7.75}",
    "{\"v\":999999999999.99}", "{\"v\":1e2}", "{\"v\":\"6,50\"}", "{\"v\":null}", "{\"v\":-0}",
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

static void check_amount(args_reader *reader, const args_field *field, uint8_t choice) {
    int64_t value = INT64_MIN;
    bool before_failing = args_failing(reader);
    args_rc result = amount_readers[choice % AMOUNT_READERS](reader, field, &value);
    check_result(reader, result, before_failing);
    if (result != ARGS_GIVEN) require(value == INT64_MIN);
    if (result != ARGS_GIVEN) return;
    require(value >= field->low && value <= field->high);
    require(value >= -largest_amount && value <= largest_amount);
}

static void check_small(args_reader *reader, const args_field *field, uint8_t choice) {
    uint16_t value = UINT16_MAX;
    bool before_failing = args_failing(reader);
    args_rc result = small_readers[choice % SMALL_READERS](reader, field, &value);
    check_result(reader, result, before_failing);
    if (result != ARGS_GIVEN) require(value == UINT16_MAX);
    if (result != ARGS_GIVEN) return;
    require(value >= field->low && value <= field->high && value <= LARGEST_SMALL);
}

static void check_tail(core_str_t tail, uint8_t choice) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    args_field field = {.name = "v", .wrong = "w", .bad = choice & 1 ? "b" : NULL, .low = lows[(choice >> 1) & 3],
                        .high = highs[(choice >> 3) & 3]};
    require(core_arena_init(&arena, arena_storage, sizeof arena_storage));
    require(core_buf_init(&text, text_storage, sizeof text_storage));
    if (!args_open(&reader, &arena, tail, &text)) return;
    if (choice & 32) field.missing = "m";
    for (uint8_t round = 0; round < 3; round++) {
        uint8_t pick = (uint8_t)(choice + round * 7);
        if (pick % 3 == 0) check_small(&reader, &field, pick / 3);
        if (pick % 3 != 0) check_amount(&reader, &field, pick / 3);
    }
    require(core_buf_len(&text) <= 1);
}

static core_str_t seeded(const uint8_t *data, size_t size) {
    const char *seed = seeds[data[1] % SEED_COUNT];
    size_t seed_len = strlen(seed);
    size_t place = 5 + data[2] % (seed_len - 5);
    size_t insert = size - HEADER_BYTES;
    if (insert > TAIL_BYTES - seed_len) insert = TAIL_BYTES - seed_len;
    memcpy(tail_storage, seed, place);
    memcpy(tail_storage + place, data + HEADER_BYTES, insert);
    memcpy(tail_storage + place + insert, seed + place, seed_len - place);
    return (core_str_t){tail_storage, seed_len + insert};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    if (data[0] & 1) {
        check_tail(seeded(data, size), (uint8_t)(data[0] >> 1));
    } else {
        check_tail((core_str_t){(const char *)data + HEADER_BYTES, size - HEADER_BYTES}, (uint8_t)(data[0] >> 1));
    }
    return 0;
}
