#ifndef LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_CATALOG_H
#define LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { ENDPOINTS_VERDICT_BYTES = 48, ENDPOINTS_HASH_BYTES = 32 };

enum {
    ENDPOINTS_ACCEPTED = 1, ENDPOINTS_NOT_FRONT = 2, ENDPOINTS_SECOND_SERVER = 3, ENDPOINTS_NAME_TAKEN = 4,
    ENDPOINTS_FULL = 5, ENDPOINTS_MALFORMED = 6
};

enum { ENDPOINTS_ENDPOINT_BYTES = 72, ENDPOINTS_ROWS_MAX = 8, ENDPOINTS_PATH_MAX = 64, ENDPOINTS_ENDPOINT_RESERVED_BYTES = 4 };

enum { ENDPOINTS_ROWS_BYTES = 584, ENDPOINTS_ROWS_HEAD_BYTES = 8, ENDPOINTS_ROWS_RESERVED_BYTES = 7 };

enum { ENDPOINTS_SERVE_MCP = 1, ENDPOINTS_VERB_CODE_MAX = 7 };

typedef struct endpoints_verdict {
    call_address address;
    uint8_t row_kind;
    uint8_t verdict;
    uint16_t row;
    uint32_t generation;
    uint32_t reserved;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
} endpoints_verdict;

typedef struct endpoints_endpoint {
    char path[ENDPOINTS_PATH_MAX];
    uint8_t path_bytes;
    uint8_t verbs;
    uint8_t serve;
    uint8_t accepted;
    uint32_t reserved;
} endpoints_endpoint;

typedef struct endpoints_rows {
    uint8_t endpoint_count;
    uint8_t reserved[ENDPOINTS_ROWS_RESERVED_BYTES];
    endpoints_endpoint endpoints[ENDPOINTS_ROWS_MAX];
} endpoints_rows;

_Static_assert(sizeof(endpoints_verdict) == ENDPOINTS_VERDICT_BYTES, "endpoints_verdict is 48 bytes");
_Static_assert(offsetof(endpoints_verdict, address) == 0, "endpoints_verdict.address is at 0");
_Static_assert(offsetof(endpoints_verdict, address.system) == 0, "endpoints_verdict.address.system is at 0");
_Static_assert(offsetof(endpoints_verdict, address.slot) == 2, "endpoints_verdict.address.slot is at 2");
_Static_assert(offsetof(endpoints_verdict, row_kind) == 4, "endpoints_verdict.row_kind is at 4");
_Static_assert(offsetof(endpoints_verdict, verdict) == 5, "endpoints_verdict.verdict is at 5");
_Static_assert(offsetof(endpoints_verdict, row) == 6, "endpoints_verdict.row is at 6");
_Static_assert(offsetof(endpoints_verdict, generation) == 8, "endpoints_verdict.generation is at 8");
_Static_assert(offsetof(endpoints_verdict, reserved) == 12, "endpoints_verdict.reserved is at 12");
_Static_assert(offsetof(endpoints_verdict, hash) == 16, "endpoints_verdict.hash is at 16");

_Static_assert(sizeof(endpoints_endpoint) == ENDPOINTS_ENDPOINT_BYTES, "endpoints_endpoint is 72 bytes");
_Static_assert(offsetof(endpoints_endpoint, path) == 0, "endpoints_endpoint.path is at 0");
_Static_assert(offsetof(endpoints_endpoint, path_bytes) == 64, "endpoints_endpoint.path_bytes is at 64");
_Static_assert(offsetof(endpoints_endpoint, verbs) == 65, "endpoints_endpoint.verbs is at 65");
_Static_assert(offsetof(endpoints_endpoint, serve) == 66, "endpoints_endpoint.serve is at 66");
_Static_assert(offsetof(endpoints_endpoint, accepted) == 67, "endpoints_endpoint.accepted is at 67");
_Static_assert(offsetof(endpoints_endpoint, reserved) == 68, "endpoints_endpoint.reserved is at 68");

_Static_assert(sizeof(endpoints_rows) == ENDPOINTS_ROWS_BYTES, "endpoints_rows is 584 bytes");
_Static_assert(offsetof(endpoints_rows, endpoint_count) == 0, "endpoints_rows.endpoint_count is at 0");
_Static_assert(offsetof(endpoints_rows, reserved) == 1, "endpoints_rows.reserved is at 1");
_Static_assert(offsetof(endpoints_rows, endpoints) == ENDPOINTS_ROWS_HEAD_BYTES, "endpoints_rows.endpoints is at 8");

enum {
    ENDPOINTS_TOOLS_MAX = 160, ENDPOINTS_FAMILIES_MAX = 24, ENDPOINTS_ACTIONS_MAX = 192,
    ENDPOINTS_TEXT_MAX = 524288, ENDPOINTS_LIST_MAX = 98304
};

enum {
    ENDPOINTS_NAME_MAX = 64, ENDPOINTS_TITLE_MAX = 128, ENDPOINTS_DESCRIPTION_MAX = 8192,
    ENDPOINTS_SCHEMA_MAX = 16384, ENDPOINTS_SUMMARY_MAX = 1024, ENDPOINTS_VERSION_MAX = 32,
    ENDPOINTS_INSTRUCTIONS_MAX = 8192, ENDPOINTS_EMAIL_MAX = 254, ENDPOINTS_SERVICE_MAX = 128
};

enum {
    ENDPOINTS_TEXT_BYTES = 8, ENDPOINTS_TOOL_BYTES = 72, ENDPOINTS_FAMILY_BYTES = 64, ENDPOINTS_ACTION_BYTES = 72,
    ENDPOINTS_SERVER_BYTES = 80, ENDPOINTS_MENU_BYTES = 26976, ENDPOINTS_TEXTS_BYTES = 524296,
    ENDPOINTS_FAMILY_RESERVED_BYTES = 3, ENDPOINTS_ACTION_RESERVED_BYTES = 5, ENDPOINTS_SERVER_RESERVED_BYTES = 6
};

typedef struct endpoints_text {
    uint32_t start;
    uint32_t bytes;
} endpoints_text;

typedef struct endpoints_tool {
    endpoints_text name;
    endpoints_text title;
    endpoints_text description;
    endpoints_text schema;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
    call_address address;
    uint16_t row;
    uint8_t annotations;
    uint8_t accepted;
} endpoints_tool;

typedef struct endpoints_family {
    endpoints_text name;
    endpoints_text title;
    endpoints_text summary;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
    uint16_t row;
    uint16_t order;
    uint8_t accepted;
    uint8_t reserved[ENDPOINTS_FAMILY_RESERVED_BYTES];
} endpoints_family;

typedef struct endpoints_action {
    endpoints_text family;
    endpoints_text name;
    endpoints_text summary;
    endpoints_text tool;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
    uint16_t row;
    uint8_t accepted;
    uint8_t reserved[ENDPOINTS_ACTION_RESERVED_BYTES];
} endpoints_action;

typedef struct endpoints_server {
    endpoints_text name;
    endpoints_text version;
    endpoints_text instructions;
    endpoints_text service_email;
    endpoints_text service_name;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
    uint8_t has_directory;
    uint8_t accepted;
    uint8_t reserved[ENDPOINTS_SERVER_RESERVED_BYTES];
} endpoints_server;

typedef struct endpoints_menu {
    uint32_t generation;
    uint32_t list_bytes;
    uint16_t tool_count;
    uint16_t family_count;
    uint16_t action_count;
    uint16_t ignored;
    endpoints_server server;
    endpoints_tool tools[ENDPOINTS_TOOLS_MAX];
    endpoints_family families[ENDPOINTS_FAMILIES_MAX];
    endpoints_action actions[ENDPOINTS_ACTIONS_MAX];
} endpoints_menu;

typedef struct endpoints_texts {
    uint32_t used;
    uint32_t reserved;
    char bytes[ENDPOINTS_TEXT_MAX];
} endpoints_texts;

_Static_assert(sizeof(endpoints_text) == ENDPOINTS_TEXT_BYTES, "endpoints_text is 8 bytes");
_Static_assert(offsetof(endpoints_text, start) == 0, "endpoints_text.start is at 0");
_Static_assert(offsetof(endpoints_text, bytes) == 4, "endpoints_text.bytes is at 4");

_Static_assert(sizeof(endpoints_tool) == ENDPOINTS_TOOL_BYTES, "endpoints_tool is 72 bytes");
_Static_assert(offsetof(endpoints_tool, name) == 0, "endpoints_tool.name is at 0");
_Static_assert(offsetof(endpoints_tool, title) == 8, "endpoints_tool.title is at 8");
_Static_assert(offsetof(endpoints_tool, description) == 16, "endpoints_tool.description is at 16");
_Static_assert(offsetof(endpoints_tool, schema) == 24, "endpoints_tool.schema is at 24");
_Static_assert(offsetof(endpoints_tool, hash) == 32, "endpoints_tool.hash is at 32");
_Static_assert(offsetof(endpoints_tool, address) == 64, "endpoints_tool.address is at 64");
_Static_assert(offsetof(endpoints_tool, row) == 68, "endpoints_tool.row is at 68");
_Static_assert(offsetof(endpoints_tool, annotations) == 70, "endpoints_tool.annotations is at 70");
_Static_assert(offsetof(endpoints_tool, accepted) == 71, "endpoints_tool.accepted is at 71");

_Static_assert(sizeof(endpoints_family) == ENDPOINTS_FAMILY_BYTES, "endpoints_family is 64 bytes");
_Static_assert(offsetof(endpoints_family, name) == 0, "endpoints_family.name is at 0");
_Static_assert(offsetof(endpoints_family, title) == 8, "endpoints_family.title is at 8");
_Static_assert(offsetof(endpoints_family, summary) == 16, "endpoints_family.summary is at 16");
_Static_assert(offsetof(endpoints_family, hash) == 24, "endpoints_family.hash is at 24");
_Static_assert(offsetof(endpoints_family, row) == 56, "endpoints_family.row is at 56");
_Static_assert(offsetof(endpoints_family, order) == 58, "endpoints_family.order is at 58");
_Static_assert(offsetof(endpoints_family, accepted) == 60, "endpoints_family.accepted is at 60");
_Static_assert(offsetof(endpoints_family, reserved) == 61, "endpoints_family.reserved is at 61");

_Static_assert(sizeof(endpoints_action) == ENDPOINTS_ACTION_BYTES, "endpoints_action is 72 bytes");
_Static_assert(offsetof(endpoints_action, family) == 0, "endpoints_action.family is at 0");
_Static_assert(offsetof(endpoints_action, name) == 8, "endpoints_action.name is at 8");
_Static_assert(offsetof(endpoints_action, summary) == 16, "endpoints_action.summary is at 16");
_Static_assert(offsetof(endpoints_action, tool) == 24, "endpoints_action.tool is at 24");
_Static_assert(offsetof(endpoints_action, hash) == 32, "endpoints_action.hash is at 32");
_Static_assert(offsetof(endpoints_action, row) == 64, "endpoints_action.row is at 64");
_Static_assert(offsetof(endpoints_action, accepted) == 66, "endpoints_action.accepted is at 66");
_Static_assert(offsetof(endpoints_action, reserved) == 67, "endpoints_action.reserved is at 67");

_Static_assert(sizeof(endpoints_server) == ENDPOINTS_SERVER_BYTES, "endpoints_server is 80 bytes");
_Static_assert(offsetof(endpoints_server, name) == 0, "endpoints_server.name is at 0");
_Static_assert(offsetof(endpoints_server, version) == 8, "endpoints_server.version is at 8");
_Static_assert(offsetof(endpoints_server, instructions) == 16, "endpoints_server.instructions is at 16");
_Static_assert(offsetof(endpoints_server, service_email) == 24, "endpoints_server.service_email is at 24");
_Static_assert(offsetof(endpoints_server, service_name) == 32, "endpoints_server.service_name is at 32");
_Static_assert(offsetof(endpoints_server, hash) == 40, "endpoints_server.hash is at 40");
_Static_assert(offsetof(endpoints_server, has_directory) == 72, "endpoints_server.has_directory is at 72");
_Static_assert(offsetof(endpoints_server, accepted) == 73, "endpoints_server.accepted is at 73");
_Static_assert(offsetof(endpoints_server, reserved) == 74, "endpoints_server.reserved is at 74");

_Static_assert(sizeof(endpoints_menu) == ENDPOINTS_MENU_BYTES, "endpoints_menu is 26976 bytes");
_Static_assert(offsetof(endpoints_menu, generation) == 0, "endpoints_menu.generation is at 0");
_Static_assert(offsetof(endpoints_menu, list_bytes) == 4, "endpoints_menu.list_bytes is at 4");
_Static_assert(offsetof(endpoints_menu, tool_count) == 8, "endpoints_menu.tool_count is at 8");
_Static_assert(offsetof(endpoints_menu, family_count) == 10, "endpoints_menu.family_count is at 10");
_Static_assert(offsetof(endpoints_menu, action_count) == 12, "endpoints_menu.action_count is at 12");
_Static_assert(offsetof(endpoints_menu, ignored) == 14, "endpoints_menu.ignored is at 14");
_Static_assert(offsetof(endpoints_menu, server) == 16, "endpoints_menu.server is at 16");
_Static_assert(offsetof(endpoints_menu, tools) == 96, "endpoints_menu.tools is at 96");
_Static_assert(offsetof(endpoints_menu, families) == 11616, "endpoints_menu.families is at 11616");
_Static_assert(offsetof(endpoints_menu, actions) == 13152, "endpoints_menu.actions is at 13152");

_Static_assert(sizeof(endpoints_texts) == ENDPOINTS_TEXTS_BYTES, "endpoints_texts is 524296 bytes");
_Static_assert(offsetof(endpoints_texts, used) == 0, "endpoints_texts.used is at 0");
_Static_assert(offsetof(endpoints_texts, reserved) == 4, "endpoints_texts.reserved is at 4");
_Static_assert(offsetof(endpoints_texts, bytes) == 8, "endpoints_texts.bytes is at 8");

enum { ENDPOINTS_STATE_BYTES = 552120 };

typedef struct endpoints_state {
    call_address own;
    uint32_t reserved;
    endpoints_rows rows;
    uint8_t endpoint_hash[ENDPOINTS_ROWS_MAX][ENDPOINTS_HASH_BYTES];
    endpoints_menu menu;
    endpoints_texts texts;
} endpoints_state;

_Static_assert(sizeof(endpoints_state) == ENDPOINTS_STATE_BYTES, "endpoints_state is 552120 bytes");
_Static_assert(offsetof(endpoints_state, own) == 0, "endpoints_state.own is at 0");
_Static_assert(offsetof(endpoints_state, reserved) == 4, "endpoints_state.reserved is at 4");
_Static_assert(offsetof(endpoints_state, rows) == 8, "endpoints_state.rows is at 8");
_Static_assert(offsetof(endpoints_state, endpoint_hash) == 592, "endpoints_state.endpoint_hash is at 592");
_Static_assert(offsetof(endpoints_state, menu) == 848, "endpoints_state.menu is at 848");
_Static_assert(offsetof(endpoints_state, texts) == 27824, "endpoints_state.texts is at 27824");

_Static_assert(ENDPOINTS_ROWS_MAX == HTTPROUTE_ROWS_MAX, "the endpoint rows are httproute's");
_Static_assert(ENDPOINTS_PATH_MAX == HTTPROUTE_PATH_MAX, "the endpoint path is httproute's");

extern const ev_entry endpoints_verdict_entry;
extern const ev_catalog endpoints_library;

bool endpoints_route_table(const endpoints_rows *rows, httproute_row *row_space, httproute_table *table);

#endif
