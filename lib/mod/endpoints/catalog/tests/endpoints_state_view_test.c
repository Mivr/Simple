#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/view/declare/declare.h"

static const declare_tool example_tool = {.name = "lamp", .title = "Lamp", .description = "Switches a lamp.", .schema = "{}",
                                          .annotations = DECLARE_IDEMPOTENT};
static const declare_endpoint example_endpoint = {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = ENDPOINTS_SERVE_MCP};
static const declare_table example = {.tools = &example_tool, .endpoints = &example_endpoint, .tool_count = 1, .endpoint_count = 1};

static endpoints_state state;
static unsigned char wire[DECLARE_WIRE_MAX];
static httproute_row space[ENDPOINTS_ROWS_MAX];
static httproute_table route;

static bool same_text(core_str_t text, const char *expected) {
    return text.len == strlen(expected) && memcmp(text.ptr, expected, text.len) == 0;
}

static bool store_endpoint(void) {
    declare_view view;
    declare_ref ref = {.row_kind = DECLARE_ENDPOINT, .row = 0};
    uint32_t bytes = declare_wire_write(&example, ref, wire, sizeof wire);
    endpoints_endpoint *endpoint = &state.rows.endpoints[0];
    if (bytes == 0 || !declare_wire_read(wire, bytes, DECLARE_ENDPOINT, &view)) {
        return false;
    }
    memcpy(endpoint->path, view.texts[0].ptr, view.texts[0].len);
    endpoint->path_bytes = (uint8_t)view.texts[0].len;
    endpoint->verbs = view.verbs;
    endpoint->serve = view.serve;
    endpoint->accepted = 1;
    state.rows.endpoint_count = 1;
    declare_wire_hash(wire, bytes, state.endpoint_hash[0]);
    return true;
}

static bool store_tool(void) {
    declare_ref ref = {.row_kind = DECLARE_TOOL, .row = 0};
    uint32_t bytes = declare_wire_write(&example, ref, (unsigned char *)state.texts.bytes, ENDPOINTS_TEXT_MAX);
    state.menu.tool_count = 1;
    state.texts.used = bytes;
    return bytes != 0;
}

static void t_the_route_reader_reads_the_rows_part_inside_the_state(ctest_t *test) {
    uint16_t found = UINT16_MAX;
    memset(&state, 0, sizeof state);
    CHECK(test, store_endpoint());
    CHECK(test, endpoints_route_table(&state.rows, space, &route));
    CHECK_EQ_U64(test, route.count, 1);
    CHECK_EQ_I64(test, httproute_match(&route, core_str_from_cstr("/mcp"), HTTPROUTE_POST, &found), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, found, 0);
    CHECK_EQ_I64(test, httproute_match(&route, core_str_from_cstr("/mcp"), HTTPROUTE_GET, &found), HTTPROUTE_NO_VERB);
    CHECK(test, route.rows[0].path.ptr == state.rows.endpoints[0].path);
    CHECK(test, (const char *)route.rows[0].path.ptr == (const char *)&state + offsetof(endpoints_state, rows) + ENDPOINTS_ROWS_HEAD_BYTES);
}

static void t_the_endpoint_hash_part_holds_the_wire_hash_of_its_row(ctest_t *test) {
    unsigned char again[DECLARE_HASH_BYTES];
    declare_ref ref = {.row_kind = DECLARE_ENDPOINT, .row = 0};
    uint32_t bytes;
    memset(&state, 0, sizeof state);
    CHECK(test, store_endpoint());
    bytes = declare_wire_write(&example, ref, wire, sizeof wire);
    declare_wire_hash(wire, bytes, again);
    CHECK_EQ_MEM(test, state.endpoint_hash[0], ENDPOINTS_HASH_BYTES, again, DECLARE_HASH_BYTES);
    CHECK_EQ_U64(test, state.endpoint_hash[1][0] | state.endpoint_hash[ENDPOINTS_ROWS_MAX - 1][ENDPOINTS_HASH_BYTES - 1], 0);
}

static void t_the_wire_reader_reads_the_texts_part_inside_the_state(ctest_t *test) {
    declare_view view;
    memset(&state, 0, sizeof state);
    CHECK(test, store_tool());
    CHECK(test, declare_wire_read((const unsigned char *)state.texts.bytes, state.texts.used, DECLARE_TOOL, &view));
    CHECK(test, same_text(view.texts[0], "lamp"));
    CHECK(test, same_text(view.texts[1], "Lamp"));
    CHECK(test, same_text(view.texts[2], "Switches a lamp."));
    CHECK(test, same_text(view.texts[3], "{}"));
    CHECK_EQ_U64(test, view.annotations, DECLARE_IDEMPOTENT);
    CHECK_EQ_U64(test, state.menu.tool_count, 1);
}

static void t_the_parts_do_not_overlap_when_all_are_filled(ctest_t *test) {
    declare_view view;
    memset(&state, 0, sizeof state);
    state.own = (call_address){.system = 1, .slot = 2};
    CHECK(test, store_endpoint());
    CHECK(test, store_tool());
    CHECK_EQ_U64(test, state.own.system, 1);
    CHECK_EQ_U64(test, state.own.slot, 2);
    CHECK_EQ_U64(test, state.reserved, 0);
    CHECK(test, endpoints_route_table(&state.rows, space, &route));
    CHECK(test, declare_wire_read((const unsigned char *)state.texts.bytes, state.texts.used, DECLARE_TOOL, &view));
    CHECK(test, same_text(view.texts[0], "lamp"));
}

CTEST_SUITE("endpoints_state_view",
            {"the_route_reader_reads_the_rows_part_inside_the_state", t_the_route_reader_reads_the_rows_part_inside_the_state},
            {"the_endpoint_hash_part_holds_the_wire_hash_of_its_row", t_the_endpoint_hash_part_holds_the_wire_hash_of_its_row},
            {"the_wire_reader_reads_the_texts_part_inside_the_state", t_the_wire_reader_reads_the_texts_part_inside_the_state},
            {"the_parts_do_not_overlap_when_all_are_filled", t_the_parts_do_not_overlap_when_all_are_filled})
