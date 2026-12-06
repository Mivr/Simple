#ifndef MCP_SRC_INTERNAL_H
#define MCP_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jsonrpc/jsonrpc.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/mcp/mcp.h"

typedef enum mcpi_era_t { MCPI_LEGACY = 0, MCPI_MODERN } mcpi_era_t;

enum {
    MCPI_HTTP_OK = 200,
    MCPI_HTTP_ACCEPTED = 202,
    MCPI_HTTP_BAD_REQUEST = 400,
    MCPI_HTTP_NOT_FOUND = 404,
    MCPI_HTTP_INTERNAL = 500
};

enum {
    MCPI_HEADER_MISMATCH = -32020,
    MCPI_UNSUPPORTED_VERSION = -32022,
    MCPI_METHOD_NOT_FOUND = -32601,
    MCPI_INVALID_PARAMS = -32602,
    MCPI_INTERNAL_ERROR = -32603
};

typedef struct mcpi_call_t {
    const mcp_server_t *srv;
    const mcp_in_t *in;
    core_arena_t *scratch;
    core_buf_t *text;
    json_writer_t *w;
    jsonrpc_req_t req;
    mcpi_era_t era;
    uint16_t status;
    bool internal_failure;
} mcpi_call_t;

typedef struct mcpi_found_t {
    size_t toolset;
    size_t tool;
    const mcp_tool_t *row;
    void *ctx;
} mcpi_found_t;

typedef struct mcpi_frame_t {
    const json_value_t *value;
    size_t next;
} mcpi_frame_t;

bool mcpi_str_valid(core_str_t s);
bool mcpi_server_valid(const mcp_server_t *srv);

const core_str_t *mcpi_versions(size_t *n);
bool mcpi_version_served(core_str_t v);
bool mcpi_version_modern(core_str_t v);
bool mcpi_version_legacy(core_str_t v);
core_str_t mcpi_version_for_initialize(const json_value_t *params);

bool mcpi_header_names(core_str_t header, core_str_t name);

bool mcpi_emit_schema(json_writer_t *w, core_arena_t *a, core_str_t schema);
bool mcpi_parse_schema(core_arena_t *arena, core_str_t schema, const json_value_t **root);
mcpi_frame_t *mcpi_frames(core_arena_t *arena);
bool mcpi_emit_value(json_writer_t *writer, mcpi_frame_t *frames, const json_value_t *value);
bool mcpi_text_of(core_arena_t *arena, mcpi_frame_t *frames, const json_value_t *value, size_t cap,
                  core_str_t *text);

core_str_t mcpi_s(const char *c);
bool mcpi_method_is(const mcpi_call_t *c, const char *method);
void mcpi_key(json_writer_t *w, const char *key);
void mcpi_key_str(json_writer_t *w, const char *key, core_str_t value);
void mcpi_key_str_if_any(json_writer_t *w, const char *key, core_str_t value);

void mcpi_reject(mcpi_call_t *c, uint16_t status, int32_t code, const char *message);
void mcpi_reject_version(mcpi_call_t *c);
void mcpi_rpc_error(mcpi_call_t *c, int32_t code, const char *message);

mcpi_era_t mcpi_era_of(const mcp_in_t *in, const jsonrpc_req_t *req);
bool mcpi_modern_admits(mcpi_call_t *c);

void mcpi_initialize(mcpi_call_t *c);
void mcpi_discover(mcpi_call_t *c);
void mcpi_ping(mcpi_call_t *c);
void mcpi_tools_list(mcpi_call_t *c);
void mcpi_tools_call(mcpi_call_t *c);

bool mcpi_tool_named(const mcp_server_t *srv, core_str_t name, mcpi_found_t *found);
void mcpi_write_text_result(mcpi_call_t *call, bool is_error);
void mcpi_admit_and_run(mcpi_call_t *call, const mcpi_found_t *found, const json_value_t *args);
void mcpi_write_annotations(json_writer_t *writer, uint8_t flags);

bool mcpi_families_valid(const mcp_server_t *srv);
void mcpi_families_list(mcpi_call_t *call);
void mcpi_family_call(mcpi_call_t *call, core_str_t name, const json_value_t *args);
uint8_t mcpi_family_flags(const mcp_server_t *srv, const mcp_family_t *family);
bool mcpi_family_description(core_arena_t *arena, const mcp_family_t *family, const json_value_t *const *schemas,
                             core_str_t *text);
bool mcpi_family_schema(json_writer_t *writer, core_arena_t *arena, const mcp_family_t *family,
                        const json_value_t *const *schemas, size_t text_cap);
#endif
