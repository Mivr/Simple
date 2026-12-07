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
    MODEL_KINDS = 12,
    MODEL_NUMBER_TEXT = 32,
    MODEL_REPEAT_TOTAL = 7000,
    MODEL_FIRST_PRINTABLE = 0x20,
    MODEL_DELETE = 0x7F
};

enum { MODEL_SPACED = 6, MODEL_PAD = 7, MODEL_RIGHT = 8, MODEL_MARK = 9, MODEL_REPEAT = 10, MODEL_MASKED = 11 };

typedef struct model_input {
    const uint8_t *data;
    size_t size;
} model_input;

typedef struct model_reader {
    const model_input *input;
    size_t position;
    uint32_t repeated;
} model_reader;

typedef struct model_expectation {
    core_buf_t *text;
    size_t column;
    size_t mark_length;
    size_t mark_column;
} model_expectation;

typedef struct model_writer {
    rows *builder;
    rows mark;
} model_writer;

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

static uint32_t model_repeat_of(model_reader *reader) {
    uint32_t wanted = (uint32_t)model_take(reader, 2);
    uint32_t left = MODEL_REPEAT_TOTAL - reader->repeated;
    uint32_t count = wanted < left ? wanted : left;
    reader->repeated += count;
    return count;
}

static void model_right(rows *builder, model_reader *reader, uint8_t key) {
    uint8_t form = (uint8_t)(model_take(reader, 1) % 3u);
    uint32_t end = (uint32_t)model_take(reader, 1);
    uint64_t value = model_take(reader, 8);
    if (form == 0) rows_unsigned_right(builder, key, value, end);
    if (form == 1) rows_signed_right(builder, key, (int64_t)value, end);
    if (form == 2) rows_cents_right(builder, key, (int64_t)value, end);
}

static void model_mark(model_writer *writer, model_reader *reader) {
    uint32_t threshold = (uint32_t)model_take(reader, 1);
    if (threshold % 2u == 0) {
        writer->mark = *writer->builder;
        return;
    }
    if (rows_shown(writer->builder) > threshold) rows_restore(writer->builder, &writer->mark);
}

static void model_repeat(rows *builder, model_reader *reader, uint8_t key) {
    uint32_t count = model_repeat_of(reader);
    uint64_t value = model_take(reader, 1);
    for (uint32_t cell = 0; cell < count; cell++) rows_unsigned(builder, key, value);
}

static void model_first_cell(rows *builder, model_reader *reader, uint8_t kind, uint8_t key) {
    switch (kind) {
    case 0: rows_begin(builder, (uint16_t)model_take(reader, 2)); break;
    case 1: rows_literal(builder, model_literal_of(reader)); break;
    case 2: rows_text(builder, key, model_text_of(reader)); break;
    case 3: rows_unsigned(builder, key, model_take(reader, 8)); break;
    case 4: rows_signed(builder, key, (int64_t)model_take(reader, 8)); break;
    default: rows_cents(builder, key, (int64_t)model_take(reader, 8)); break;
    }
}

static uint8_t model_rule_of(model_reader *reader) {
    return (uint8_t)(ROWS_MASK_SPACE + model_take(reader, 1) % 2u);
}

static void model_masked(rows *builder, model_reader *reader, uint8_t key) {
    uint8_t rule = model_rule_of(reader);
    rows_text_masked(builder, key, model_text_of(reader), rule);
}

static void model_cell(model_writer *writer, model_reader *reader, uint8_t kind) {
    uint8_t key = (uint8_t)model_take(reader, 1);
    switch (kind) {
    case MODEL_SPACED: rows_text_spaced(writer->builder, key, model_text_of(reader)); break;
    case MODEL_MASKED: model_masked(writer->builder, reader, key); break;
    case MODEL_PAD: rows_pad_to(writer->builder, (uint32_t)model_take(reader, 1)); break;
    case MODEL_RIGHT: model_right(writer->builder, reader, key); break;
    case MODEL_MARK: model_mark(writer, reader); break;
    case MODEL_REPEAT: model_repeat(writer->builder, reader, key); break;
    default: model_first_cell(writer->builder, reader, kind, key); break;
    }
}

static void model_fill(rows *builder, const void *subject) {
    model_reader reader = {.input = subject, .position = 0};
    model_writer writer = {.builder = builder, .mark = *builder};
    while (reader.position < reader.input->size) model_cell(&writer, &reader, (uint8_t)(model_take(&reader, 1) % MODEL_KINDS));
}

static void model_put(model_expectation *expect, const char *bytes, size_t length) {
    if (length == 0) return;
    core_buf_put(expect->text, bytes, length);
    for (size_t position = 0; position < length; position++) expect->column = bytes[position] == '\n' ? 0 : expect->column + 1;
}

static void model_spaces(model_expectation *expect, size_t column) {
    while (expect->column < column) model_put(expect, " ", 1);
}

static size_t model_number_text(uint8_t form, uint64_t raw, char shown[MODEL_NUMBER_TEXT]) {
    bool negative = form != 0 && (raw >> 63u) != 0;
    uint64_t magnitude = negative ? 0u - raw : raw;
    int length = form == 2 ? snprintf(shown, MODEL_NUMBER_TEXT, "%s%" PRIu64 ".%02" PRIu64, negative ? "-" : "",
                                      magnitude / 100u, magnitude % 100u)
                           : snprintf(shown, MODEL_NUMBER_TEXT, "%s%" PRIu64, negative ? "-" : "", magnitude);
    require(length > 0 && length < MODEL_NUMBER_TEXT);
    return (size_t)length;
}

static void model_put_number(model_expectation *expect, uint8_t form, uint64_t raw, size_t end) {
    char shown[MODEL_NUMBER_TEXT];
    size_t length = model_number_text(form, raw, shown);
    if (end > length) model_spaces(expect, end - length);
    model_put(expect, shown, length);
}

static void model_put_spaced(model_expectation *expect, core_str_t text) {
    for (size_t position = 0; position < text.len; position++) {
        unsigned char byte = (unsigned char)text.ptr[position];
        model_put(expect, byte < MODEL_FIRST_PRINTABLE ? " " : text.ptr + position, 1);
    }
}

static void model_expect_masked(model_expectation *expect, model_reader *reader) {
    uint8_t rule = model_rule_of(reader);
    core_str_t text = model_text_of(reader);
    for (size_t position = 0; position < text.len; position++) {
        unsigned char byte = (unsigned char)text.ptr[position];
        bool control = byte < MODEL_FIRST_PRINTABLE || byte == MODEL_DELETE;
        model_put(expect, control ? (rule == ROWS_MASK_SPACE ? " " : "?") : text.ptr + position, 1);
    }
}

static void model_expect_mark(model_expectation *expect, model_reader *reader) {
    uint32_t threshold = (uint32_t)model_take(reader, 1);
    size_t length = core_buf_len(expect->text);
    if (threshold % 2u == 0) {
        expect->mark_length = length;
        expect->mark_column = expect->column;
        return;
    }
    if (length <= threshold) return;
    core_buf_truncate(expect->text, expect->mark_length);
    expect->column = expect->mark_column;
}

static void model_expect_repeat(model_expectation *expect, model_reader *reader) {
    char shown[MODEL_NUMBER_TEXT];
    uint32_t count = model_repeat_of(reader);
    size_t length = model_number_text(0, model_take(reader, 1), shown);
    for (uint32_t cell = 0; cell < count; cell++) model_put(expect, shown, length);
}

static void model_expect_right(model_expectation *expect, model_reader *reader) {
    uint8_t form = (uint8_t)(model_take(reader, 1) % 3u);
    uint32_t end = (uint32_t)model_take(reader, 1);
    model_put_number(expect, form, model_take(reader, 8), end);
}

static void model_expect_first(model_expectation *expect, model_reader *reader, uint8_t kind) {
    core_str_t written = {NULL, 0};
    if (kind == 0) (void)model_take(reader, 2);
    if (kind == 1) written = core_str_from_cstr(model_literal_of(reader));
    if (kind == 2) written = model_text_of(reader);
    if (kind >= 3) model_put_number(expect, (uint8_t)(kind - 3), model_take(reader, 8), 0);
    model_put(expect, written.ptr, written.len);
}

static void model_expect_cell(model_expectation *expect, model_reader *reader, uint8_t kind) {
    (void)model_take(reader, 1);
    switch (kind) {
    case MODEL_SPACED: model_put_spaced(expect, model_text_of(reader)); break;
    case MODEL_MASKED: model_expect_masked(expect, reader); break;
    case MODEL_PAD: model_spaces(expect, (size_t)model_take(reader, 1)); break;
    case MODEL_RIGHT: model_expect_right(expect, reader); break;
    case MODEL_MARK: model_expect_mark(expect, reader); break;
    case MODEL_REPEAT: model_expect_repeat(expect, reader); break;
    default: model_expect_first(expect, reader, kind); break;
    }
}

static size_t model_expect(core_buf_t *text, const model_input *input) {
    model_reader reader = {.input = input, .position = 0};
    model_expectation expect = {.text = text};
    while (reader.position < input->size) model_expect_cell(&expect, &reader, (uint8_t)(model_take(&reader, 1) % MODEL_KINDS));
    return core_buf_overflow(text) ? SIZE_MAX : core_buf_len(text);
}

static bool model_guards_kept(uint32_t bytes) {
    for (uint32_t index = 0; index < MODEL_GUARD_BYTES; index++) {
        if (model_area[index] != MODEL_GUARD || model_area[MODEL_GUARD_BYTES + bytes + index] != MODEL_GUARD) return false;
    }
    return true;
}

static void model_compare(uint32_t bytes, size_t expected) {
    core_buf_t rendered;
    rows_render_rc result;
    require(core_buf_init(&rendered, model_rendered, sizeof model_rendered));
    result = rows_render(model_area + MODEL_GUARD_BYTES, bytes, &rendered);
    require(result != ROWS_MALFORMED);
    if (expected == SIZE_MAX) return;
    if (expected > ROWS_TEXT_MAX) {
        require(result == ROWS_TOO_LONG && core_buf_len(&rendered) == 0);
        return;
    }
    require(result == ROWS_RENDERED && core_buf_len(&rendered) == expected);
    require(memcmp(model_rendered, model_storage, expected) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    model_input input = {.data = data, .size = size};
    rows_reply reply = {.fill = model_fill, .subject = &input};
    call_reply fixed = {0};
    core_buf_t expected;
    uint32_t bytes = rows_prepare(&reply, 9, &fixed);
    size_t length;
    require(core_buf_init(&expected, model_storage, sizeof model_storage));
    length = model_expect(&expected, &input);
    memset(model_area, MODEL_GUARD, sizeof model_area);
    if (fixed.overflow != 0) {
        require(bytes == 0 && fixed.bytes == 0 && fixed.rows == 0 && fixed.conn == 9 && length >= ROWS_TEXT_MAX);
        return 0;
    }
    require(bytes == fixed.bytes && bytes <= ROWS_TAIL_MAX);
    rows_fill(&reply, model_area + MODEL_GUARD_BYTES, bytes);
    require(model_guards_kept(bytes));
    require(bytes == 0 || model_area[MODEL_GUARD_BYTES] == ROWS_TAG_ROW);
    model_compare(bytes, length);
    return 0;
}
