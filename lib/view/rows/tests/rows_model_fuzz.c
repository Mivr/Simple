#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/rows/rows.h"

enum {
    MODEL_GUARD_BYTES = 32,
    MODEL_GUARD = 0x5A,
    MODEL_AREA_BYTES = MODEL_GUARD_BYTES + ROWS_TAIL_MAX + MODEL_GUARD_BYTES,
    MODEL_TEXT_BYTES = 160000,
    MODEL_LITERAL_BYTES = 65536,
    MODEL_KINDS = 6,
    MODEL_NUMBER_TEXT = 32
};

typedef struct {
    const uint8_t *data;
    size_t size;
} model_input;

typedef struct {
    const model_input *input;
    size_t position;
} model_reader;

static unsigned char model_area[MODEL_AREA_BYTES];
static char model_literal[MODEL_LITERAL_BYTES + 1];
static char model_storage[MODEL_TEXT_BYTES];
static char model_rendered[ROWS_TEXT_MAX + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t model_take(model_reader *reader, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < width; index++) {
        uint64_t byte = reader->position < reader->input->size ? reader->input->data[reader->position] : 0;
        reader->position++;
        value |= byte << (8u * index);
    }
    return value;
}

static const char *model_literal_of(model_reader *reader) {
    size_t length = (size_t)model_take(reader, 2) % (MODEL_LITERAL_BYTES - 1);
    char byte = (char)model_take(reader, 1);
    memset(model_literal, byte == '\0' ? 'z' : byte, length);
    model_literal[length] = '\0';
    return model_literal;
}

static core_str_t model_text_of(model_reader *reader) {
    size_t length = (size_t)model_take(reader, 1);
    size_t start = reader->position < reader->input->size ? reader->position : reader->input->size;
    size_t left = reader->input->size - start;
    reader->position += length;
    return (core_str_t){(const char *)reader->input->data + start, length < left ? length : left};
}

static void model_cell(rows *builder, model_reader *reader, uint8_t kind) {
    uint8_t key = (uint8_t)model_take(reader, 1);
    switch (kind) {
    case 0: rows_begin(builder, (uint16_t)model_take(reader, 2)); break;
    case 1: rows_literal(builder, model_literal_of(reader)); break;
    case 2: rows_text(builder, key, model_text_of(reader)); break;
    case 3: rows_unsigned(builder, key, model_take(reader, 8)); break;
    case 4: rows_signed(builder, key, (int64_t)model_take(reader, 8)); break;
    default: rows_cents(builder, key, (int64_t)model_take(reader, 8)); break;
    }
}

static void model_fill(rows *builder, const void *subject) {
    model_reader reader = {.input = subject, .position = 0};
    while (reader.position < reader.input->size) model_cell(builder, &reader, (uint8_t)(model_take(&reader, 1) % MODEL_KINDS));
}

static void model_put_number(core_buf_t *text, uint8_t kind, uint64_t raw) {
    char shown[MODEL_NUMBER_TEXT];
    bool negative = kind != 3 && (raw >> 63u) != 0;
    uint64_t magnitude = negative ? 0u - raw : raw;
    int length = kind == 5 ? snprintf(shown, sizeof shown, "%s%" PRIu64 ".%02" PRIu64, negative ? "-" : "",
                                      magnitude / 100u, magnitude % 100u)
                           : snprintf(shown, sizeof shown, "%s%" PRIu64, negative ? "-" : "", magnitude);
    require(length > 0 && (size_t)length < sizeof shown);
    core_buf_put(text, shown, (size_t)length);
}

static void model_expect(core_buf_t *text, const model_input *input) {
    model_reader reader = {.input = input, .position = 0};
    while (reader.position < input->size) {
        uint8_t kind = (uint8_t)(model_take(&reader, 1) % MODEL_KINDS);
        uint8_t key = (uint8_t)model_take(&reader, 1);
        (void)key;
        if (kind == 0) (void)model_take(&reader, 2);
        if (kind == 1) core_buf_put_str(text, core_str_from_cstr(model_literal_of(&reader)));
        if (kind == 2) core_buf_put_str(text, model_text_of(&reader));
        if (kind >= 3) model_put_number(text, kind, model_take(&reader, 8));
    }
}

static bool model_guards_kept(uint32_t bytes) {
    for (uint32_t index = 0; index < MODEL_GUARD_BYTES; index++) {
        if (model_area[index] != MODEL_GUARD || model_area[MODEL_GUARD_BYTES + bytes + index] != MODEL_GUARD) return false;
    }
    return true;
}

static void model_compare(uint32_t bytes, const model_input *input) {
    core_buf_t expected;
    core_buf_t rendered;
    rows_render_rc result;
    require(core_buf_init(&expected, model_storage, sizeof model_storage));
    require(core_buf_init(&rendered, model_rendered, sizeof model_rendered));
    model_expect(&expected, input);
    require(!core_buf_overflow(&expected));
    result = rows_render(model_area + MODEL_GUARD_BYTES, bytes, &rendered);
    if (core_buf_len(&expected) > ROWS_TEXT_MAX) {
        require(result == ROWS_TOO_LONG && core_buf_len(&rendered) == 0);
        return;
    }
    require(result == ROWS_RENDERED && core_buf_len(&rendered) == core_buf_len(&expected));
    require(memcmp(model_rendered, model_storage, core_buf_len(&expected)) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    model_input input = {.data = data, .size = size};
    rows_reply reply = {.fill = model_fill, .subject = &input};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, 9, &fixed);
    memset(model_area, MODEL_GUARD, sizeof model_area);
    if (fixed.overflow != 0) {
        require(bytes == 0 && fixed.bytes == 0 && fixed.rows == 0 && fixed.conn == 9);
        return 0;
    }
    require(bytes == fixed.bytes && bytes <= ROWS_TAIL_MAX);
    rows_fill(&reply, model_area + MODEL_GUARD_BYTES, bytes);
    require(model_guards_kept(bytes));
    require(bytes == 0 || model_area[MODEL_GUARD_BYTES] == ROWS_TAG_ROW);
    model_compare(bytes, &input);
    return 0;
}
