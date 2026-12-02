#include "lib/mod/endpoints/tests/endpoints_rows.h"

#include <string.h>

enum { ROWS_TEXT_SLOTS = 6, ROWS_TEXT_BYTES = 16400, ROWS_TEXTS = 5 };

static char rows_texts[ROWS_TEXT_SLOTS][ROWS_TEXT_BYTES];

call_address rows_address(uint16_t system, uint16_t slot) {
    return (call_address){.system = system, .slot = slot};
}

const char *rows_text(uint8_t slot, char fill, uint32_t count) {
    if (slot >= ROWS_TEXT_SLOTS || count >= ROWS_TEXT_BYTES) return "";
    memset(rows_texts[slot], fill, count);
    rows_texts[slot][count] = '\0';
    return rows_texts[slot];
}

static uint8_t kind_of(const declare_table *table) {
    if (table->tool_count > 0) return DECLARE_TOOL;
    if (table->family_count > 0) return DECLARE_FAMILY;
    if (table->action_count > 0) return DECLARE_ACTION;
    if (table->server != NULL) return DECLARE_SERVER;
    return table->endpoint_count > 0 ? DECLARE_ENDPOINT : 0;
}

void rows_rehash(bench_record *record) {
    uint32_t bytes = record->row.wire_bytes > DECLARE_WIRE_MAX ? DECLARE_WIRE_MAX : record->row.wire_bytes;
    declare_wire_hash(record->wire, bytes, record->row.hash);
}

bool rows_make(bench_record *record, call_address address, uint16_t row, const declare_table *table) {
    uint8_t row_kind = kind_of(table);
    declare_ref ref = {.row_kind = row_kind, .row = 0};
    memset(&record->row, 0, sizeof record->row);
    record->row.address = address;
    record->row.row_kind = row_kind;
    record->row.row = row;
    record->row.wire_bytes = declare_wire_write(table, ref, record->wire, DECLARE_WIRE_MAX);
    rows_rehash(record);
    return record->row.wire_bytes > 0;
}

bool rows_tool(bench_record *record, call_address address, uint16_t row, const declare_tool *tool) {
    declare_table table = {.tools = tool, .tool_count = 1};
    return rows_make(record, address, row, &table);
}

bool rows_family(bench_record *record, uint16_t row, const declare_family *family) {
    declare_table table = {.families = family, .family_count = 1};
    return rows_make(record, endpoints_bench_front(), row, &table);
}

bool rows_action(bench_record *record, uint16_t row, const declare_action *action) {
    declare_table table = {.actions = action, .action_count = 1};
    return rows_make(record, endpoints_bench_front(), row, &table);
}

bool rows_server(bench_record *record, uint16_t row, const declare_server *server) {
    declare_table table = {.server = server};
    return rows_make(record, endpoints_bench_front(), row, &table);
}

bool rows_endpoint(bench_record *record, uint16_t row, const declare_endpoint *endpoint) {
    declare_table table = {.endpoints = endpoint, .endpoint_count = 1};
    return rows_make(record, endpoints_bench_front(), row, &table);
}

void rows_filled(bench_record *record, uint8_t row_kind, const uint16_t *lengths, char fill) {
    uint32_t place = ROWS_HEADER_BYTES;
    memset(record->wire, 0, ROWS_HEADER_BYTES);
    for (uint8_t index = 0; index < ROWS_TEXTS; index++) {
        record->wire[2 * index] = (unsigned char)(lengths[index] & 0xFFu);
        record->wire[2 * index + 1] = (unsigned char)(lengths[index] >> 8);
        if (place + lengths[index] > DECLARE_WIRE_MAX) return;
        memset(record->wire + place, fill + index, lengths[index]);
        place += lengths[index];
    }
    record->row.row_kind = row_kind;
    record->row.wire_bytes = place;
    rows_rehash(record);
}
