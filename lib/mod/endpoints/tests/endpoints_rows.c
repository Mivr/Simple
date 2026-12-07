#include "lib/mod/endpoints/tests/endpoints_rows.h"

#include <string.h>

enum { ROWS_TEXT_SLOTS = 6, ROWS_TEXT_BYTES = 16400, ROWS_TEXTS = 5 };

static char rows_texts[ROWS_TEXT_SLOTS][ROWS_TEXT_BYTES];

call_address rows_address(uint16_t system, uint16_t slot) {
    return (call_address){.system = system, .slot = slot};
}

const char *endpoints_rows_text(uint8_t slot, char fill, uint32_t count) {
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

static const char *const rows_names[8] = {"alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta", ""};
static const char *const rows_tools[8] = {"t_alpha", "t_beta", "t_gamma", "t_delta", "t_eps", "t_zeta", "t_eta", ""};
static const char *const rows_paths[8] = {"/p0", "/p1", "/p2", "/p3", "/p4", "noslash", "/a b", "/p?q"};
static const uint8_t rows_annotations[5] = {0, DECLARE_READ_ONLY, DECLARE_DESTRUCTIVE, DECLARE_IDEMPOTENT, 6};

static uint8_t generated_kind(const uint8_t *bytes) {
    uint8_t choice = bytes[0] % 8;
    if (choice < 5) return (uint8_t)(choice + 1);
    return choice == 5 ? 0 : (choice == 6 ? 6 : bytes[1]);
}

static call_address generated_address(const uint8_t *bytes) {
    switch (bytes[1] % 5) {
    case 0: return rows_address(2, 1);
    case 1: return rows_address(1, 3);
    case 2: return rows_address(bytes[2], (uint16_t)(bytes[3] % 7));
    default: return endpoints_bench_front();
    }
}

static uint16_t generated_row(const uint8_t *bytes) {
    static const uint16_t edges[4] = {ENDPOINTS_FAMILIES_MAX - 1, ENDPOINTS_FAMILIES_MAX, DECLARE_ROW_MAX,
                                      DECLARE_ROW_MAX + 1};
    uint8_t choice = bytes[2] % 8;
    if (choice < 4) return (uint16_t)(bytes[3] % 6);
    return choice == 7 && (bytes[3] & 1u) ? (uint16_t)(bytes[3] * 257u) : edges[choice - 4];
}

static declare_tool generated_tool;
static declare_family generated_family;
static declare_action generated_action;
static declare_server generated_server;
static declare_endpoint generated_endpoint;

static const char *generated_long(uint8_t flag, uint8_t slot, uint32_t bytes, const char *otherwise) {
    return flag != 0 ? endpoints_rows_text(slot, (char)('v' + slot), bytes) : otherwise;
}

static void generated_rows(const uint8_t *bytes) {
    generated_tool = (declare_tool){rows_names[bytes[3] % 8], rows_names[bytes[4] % 8],
                                    generated_long(bytes[6] & 32u, 5, 4000, "x"), generated_long(bytes[5] & 1u, 4, 3000, "{}"),
                                    rows_annotations[bytes[7] % 5], {0}};
    generated_family = (declare_family){rows_names[bytes[3] % 8], rows_names[bytes[4] % 8], "summary", bytes[7], {0}};
    generated_action = (declare_action){rows_names[bytes[4] % 8], rows_names[bytes[3] % 8], "do", rows_tools[bytes[5] % 8]};
    generated_server = (declare_server){rows_names[bytes[3] % 8], "1.0", "ask", "a@example.org", "Reader",
                                        (uint8_t)(bytes[7] & 1u), {0}};
    generated_endpoint = (declare_endpoint){rows_paths[bytes[3] % 8], (uint8_t)(1 + bytes[4] % 127), 1, bytes[7], {0}};
    if (bytes[6] & 4u) generated_endpoint.verbs = 0;
    if (bytes[6] & 8u) generated_endpoint.serve = 2;
}

static declare_table generated_table(uint8_t row_kind) {
    switch (row_kind) {
    case DECLARE_FAMILY: return (declare_table){.families = &generated_family, .family_count = 1};
    case DECLARE_ACTION: return (declare_table){.actions = &generated_action, .action_count = 1};
    case DECLARE_SERVER: return (declare_table){.server = &generated_server};
    case DECLARE_ENDPOINT: return (declare_table){.endpoints = &generated_endpoint, .endpoint_count = 1};
    default: return (declare_table){.tools = &generated_tool, .tool_count = 1};
    }
}

static bool generated_wire(bench_record *record, const uint8_t *bytes, uint8_t row_kind) {
    declare_table table;
    generated_rows(bytes);
    table = generated_table(row_kind);
    return rows_make(record, generated_address(bytes), generated_row(bytes), &table);
}

void rows_generated(bench_record *record, const uint8_t *bytes) {
    uint8_t row_kind = generated_kind(bytes);
    if (!generated_wire(record, bytes, row_kind)) memset(&record->row, 0, sizeof record->row);
    record->row.row_kind = row_kind;
    if ((bytes[6] & 16u) && row_kind == DECLARE_TOOL) record->wire[ROWS_ANNOTATIONS_AT] = 3;
    if ((bytes[6] & 2u) && (bytes[0] & 128u) && record->row.wire_bytes > 0) record->row.wire_bytes -= 1 + bytes[7] % record->row.wire_bytes;
    rows_rehash(record);
    if ((bytes[6] & 1u) && (bytes[0] & 64u)) record->row.hash[bytes[5] % DECLARE_HASH_BYTES] ^= 0x5Au;
}
