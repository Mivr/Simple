#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { OWN_ENTRIES = 20, PAYLOAD_CAP = 4300, HEADER_BYTES = 2, SPAN_MAX = 2, RANGE_ROWS = 29 };

typedef struct span {
    uint8_t offset;
    uint8_t bytes;
} span;

typedef struct shape {
    uint16_t fixed;
    uint16_t tail_max;
    span reserved[SPAN_MAX];
    span parts[SPAN_MAX];
} shape;

typedef struct range_row {
    uint8_t entry;
    uint8_t offset;
    uint8_t bytes;
    bool is_signed;
    int64_t low;
    int64_t high;
} range_row;

static const shape shapes[OWN_ENTRIES] = {
    {40, 0, {{37, 3}}, {{0, 0}}},          {24, 56, {{18, 6}}, {{16, 2}}},       {24, 56, {{18, 6}}, {{16, 2}}},
    {8, 68, {{3, 5}}, {{1, 1}, {2, 1}}},   {16, 0, {{0, 0}}, {{0, 0}}},         {32, 0, {{0, 0}}, {{0, 0}}},
    {24, 56, {{18, 6}}, {{16, 2}}},        {16, 0, {{0, 0}}, {{0, 0}}},          {40, 0, {{33, 7}}, {{0, 0}}},
    {40, 0, {{33, 7}}, {{0, 0}}},          {40, 0, {{37, 3}}, {{0, 0}}},         {24, 56, {{18, 6}}, {{16, 2}}},
    {24, 56, {{18, 6}}, {{16, 2}}},        {8, 68, {{3, 5}}, {{1, 1}, {2, 1}}},  {16, 0, {{0, 0}}, {{0, 0}}},
    {24, 0, {{17, 7}}, {{0, 0}}},          {32, 0, {{0, 0}}, {{0, 0}}},          {24, 56, {{18, 6}}, {{16, 2}}},
    {16, 0, {{0, 0}}, {{0, 0}}},           {72, 4096, {{15, 1}, {70, 2}}, {{64, 2}, {0, 0}}}};

static const range_row ranges[RANGE_ROWS] = {
    {1, 16, 2, false, 0, 56},  {2, 16, 2, false, 0, 56},  {3, 1, 1, false, 0, 28},  {3, 2, 1, false, 0, 40},
    {6, 16, 2, false, 0, 56},  {10, 32, 1, false, 1, 8},  {10, 34, 1, false, 0, 4}, {10, 35, 1, false, 0, 3},
    {10, 36, 1, false, 0, 1},  {11, 16, 2, false, 0, 56}, {12, 16, 2, false, 0, 56}, {13, 0, 1, false, 1, 8},
    {13, 1, 1, false, 0, 28},  {13, 2, 1, false, 0, 40},  {15, 16, 1, false, 1, 5},  {17, 16, 2, false, 0, 56},
    {19, 12, 2, false, 0, 159}, {19, 14, 1, false, 1, 3}, {19, 24, 2, false, 1, 16}, {19, 26, 2, false, 1, 5},
    {19, 28, 4, false, 0, 65472}, {19, 32, 8, true, 0, INT64_MAX}, {19, 40, 4, true, 0, 84005},
    {19, 44, 4, true, 0, 84005}, {19, 64, 2, false, 0, 4096}, {19, 66, 1, false, 0, 50}, {19, 67, 1, false, 0, 8},
    {19, 68, 1, false, 0, 1},  {19, 69, 1, false, 1, 6}};

static unsigned char buffer[PAYLOAD_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t load(const unsigned char *bytes, uint32_t offset, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < width; index++) value |= (uint64_t)bytes[offset + index] << (8 * index);
    return value;
}

static bool reserved_is_zero(const shape *model, uint32_t length) {
    for (size_t index = 0; index < SPAN_MAX; index++) {
        for (uint32_t byte = 0; byte < model->reserved[index].bytes && model->reserved[index].offset + byte < length; byte++)
            if (buffer[model->reserved[index].offset + byte] != 0) return false;
    }
    return true;
}

static evcat_validity model_layout(const shape *model, uint32_t length) {
    uint64_t remaining;
    if (length < model->fixed) return EVCAT_SHORT;
    if (length > (uint32_t)model->fixed + model->tail_max) return EVCAT_LONG;
    if (!reserved_is_zero(model, length)) return EVCAT_NOT_ZERO;
    remaining = length - model->fixed;
    for (size_t index = 0; index < SPAN_MAX && model->parts[index].bytes != 0; index++) {
        uint64_t part = load(buffer, model->parts[index].offset, model->parts[index].bytes);
        if (part > remaining) return EVCAT_TAIL_MISMATCH;
        remaining -= part;
    }
    return remaining == 0 ? EVCAT_VALID : EVCAT_TAIL_MISMATCH;
}

static bool in_range(const range_row *row) {
    int64_t value = (int64_t)load(buffer, row->offset, row->bytes);
    if (row->is_signed && row->bytes == 4) value = (int32_t)value;
    return value >= row->low && value <= row->high;
}

static evcat_validity model_values(uint8_t entry) {
    for (size_t index = 0; index < RANGE_ROWS; index++) {
        if (ranges[index].entry == entry && !in_range(&ranges[index])) return EVCAT_OUT_OF_RANGE;
    }
    return EVCAT_VALID;
}

static void shape_payload(const shape *model, uint32_t *length) {
    uint32_t tail = *length > model->fixed ? *length - model->fixed : 0;
    if (tail > model->tail_max) tail = model->tail_max;
    *length = model->fixed + tail;
    for (size_t index = 0; index < SPAN_MAX; index++)
        for (uint32_t byte = 0; byte < model->reserved[index].bytes; byte++) buffer[model->reserved[index].offset + byte] = 0;
    if (model->parts[0].bytes == 0) return;
    buffer[model->parts[0].offset] = (unsigned char)(tail & 0xFF);
    if (model->parts[0].bytes == 2) buffer[model->parts[0].offset + 1] = (unsigned char)(tail >> 8);
    if (model->parts[1].bytes != 0) {
        buffer[model->parts[0].offset] = (unsigned char)(tail / 2);
        buffer[model->parts[1].offset] = (unsigned char)(tail - tail / 2);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t entry;
    uint32_t length;
    evcat_validity layout;
    if (size < HEADER_BYTES) return 0;
    entry = data[0] % OWN_ENTRIES;
    length = (uint32_t)(size - HEADER_BYTES > PAYLOAD_CAP ? PAYLOAD_CAP : size - HEADER_BYTES);
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, data + HEADER_BYTES, length);
    if ((data[1] & 1) != 0) shape_payload(&shapes[entry], &length);
    layout = evcat_layout(calendar_catalog.entries[entry], buffer, length);
    require(layout == model_layout(&shapes[entry], length));
    if (layout == EVCAT_VALID) require(evcat_values(calendar_catalog.entries[entry], buffer, length) == model_values(entry));
    else require((uint32_t)evcat_values(calendar_catalog.entries[entry], buffer, length) <= EVCAT_OUT_OF_RANGE);
    return 0;
}
