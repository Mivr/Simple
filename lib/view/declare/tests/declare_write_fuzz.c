#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/declare/declare.h"

enum { TEXTS = 5, PREFIX = 10, GUARD = 16, FILL = 0xA5, STRETCH_LIMIT = 16400 };

static char texts[TEXTS][STRETCH_LIMIT + 1];
static unsigned char area[GUARD + DECLARE_WIRE_MAX + GUARD];
static declare_tool tool;
static declare_family family;
static declare_action action;
static declare_server server;
static declare_endpoint endpoint;
static declare_table table;
static const uint8_t text_counts[6] = {0, 4, 3, 4, 5, 1};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void split_texts(const uint8_t *data, size_t size) {
    size_t length[TEXTS] = {0};
    uint8_t index = 0;
    for (size_t place = 0; place < size && index < TEXTS; place++) {
        if (data[place] == 0) {
            index++;
            continue;
        }
        if (length[index] < STRETCH_LIMIT) texts[index][length[index]++] = (char)data[place];
    }
    for (index = 0; index < TEXTS; index++) texts[index][length[index]] = '\0';
}

static void stretch(const uint8_t *data) {
    size_t length = ((size_t)data[8] << 8 | data[9]) % STRETCH_LIMIT;
    char *text = texts[data[7] % TEXTS];
    memset(text, 'z', length);
    text[length] = '\0';
}

static void build_rows(const uint8_t *data) {
    uint16_t order = (uint16_t)(data[2] | data[3] << 8);
    uint8_t reserved = data[6] == 0xEE ? 1 : 0;
    tool = (declare_tool){.name = texts[0], .title = texts[1], .description = texts[2], .schema = texts[3],
                          .annotations = data[1], .reserved = {reserved}};
    family = (declare_family){.name = texts[0], .title = texts[1], .summary = texts[2], .order = order,
                              .reserved = {reserved}};
    action = (declare_action){.family = texts[0], .name = texts[1], .summary = texts[2], .tool = texts[3]};
    server = (declare_server){.name = texts[0], .version = texts[1], .instructions = texts[2],
                              .service_email = texts[3], .service_name = texts[4], .has_directory = data[1],
                              .reserved = {reserved}};
    endpoint = (declare_endpoint){.path = texts[0], .verbs = data[4], .serve = data[5], .order = order,
                                  .reserved = {reserved}};
}

static void single_row_table(uint8_t row_kind) {
    table = (declare_table){0};
    if (row_kind == DECLARE_TOOL) table = (declare_table){.tools = &tool, .tool_count = 1};
    if (row_kind == DECLARE_FAMILY) table = (declare_table){.families = &family, .family_count = 1};
    if (row_kind == DECLARE_ACTION) table = (declare_table){.actions = &action, .action_count = 1};
    if (row_kind == DECLARE_SERVER) table = (declare_table){.server = &server};
    if (row_kind == DECLARE_ENDPOINT) table = (declare_table){.endpoints = &endpoint, .endpoint_count = 1};
}

static bool same_text(core_str_t seen, const char *expected) {
    size_t length = strlen(expected);
    return seen.len == length && (length == 0 || memcmp(seen.ptr, expected, length) == 0);
}

static bool untouched(size_t start, size_t end) {
    for (size_t place = start; place < end; place++) {
        if (area[place] != FILL) return false;
    }
    return true;
}

static void check_read_back(uint8_t row_kind, uint32_t bytes) {
    declare_view view;
    uint32_t again;
    require(declare_wire_read(area + GUARD, bytes, row_kind, &view));
    again = declare_wire_write(&table, (declare_ref){.row_kind = row_kind, .row = 0}, area + GUARD, bytes);
    require(again == bytes);
    for (uint8_t index = 0; index < TEXTS; index++) {
        require(index < text_counts[row_kind] ? same_text(view.texts[index], texts[index]) : view.texts[index].len == 0);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t row_kind;
    uint32_t measured, capacity, written;
    declare_ref ref;
    if (size < PREFIX) return 0;
    row_kind = (uint8_t)(data[0] % 6);
    ref = (declare_ref){.row_kind = row_kind, .row = 0};
    split_texts(data + PREFIX, size - PREFIX);
    if (data[7] & 0x80) stretch(data);
    build_rows(data);
    single_row_table(row_kind);
    measured = declare_wire_bytes(&table, ref);
    require(row_kind == 0 ? measured == 0 : (measured > 0) == (declare_table_check(&table) == DECLARE_FINE));
    capacity = data[6] < 0x10 && measured > 0 ? measured - data[6] % 2 : DECLARE_WIRE_MAX;
    memset(area, FILL, sizeof area);
    written = declare_wire_write(&table, ref, area + GUARD, capacity);
    require(written == (capacity >= measured ? measured : 0));
    require(untouched(0, GUARD) && untouched(GUARD + written, sizeof area));
    if (written > 0) check_read_back(row_kind, written);
    return 0;
}
