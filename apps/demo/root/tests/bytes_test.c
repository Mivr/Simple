#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { FRONT_NUMBER = KIT_FRONT + 1, TALLY_NUMBER = KIT_TALLY + 1 };

static const char TOOLS_LIST[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";
static const char INITIALIZE[] =
    "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\","
    "\"capabilities\":{},\"clientInfo\":{\"name\":\"sample\",\"version\":\"1.0\"}}}";

typedef uint32_t (*request_fn)(uint64_t at_ms);

typedef struct bytes_walk {
    uint64_t index;
    uint64_t from;
    uint64_t bytes;
    uint32_t records;
} bytes_walk;

static bool is_tick(const kit_record *record) {
    return (record->system == FRONT_NUMBER && record->kind == MCP_CLOCK_TICK) ||
           (record->system == TALLY_NUMBER && record->kind == COUNTS_CLOCK_TICK);
}

static bool add_up(void *context, const kit_record *record) {
    bytes_walk *walk = context;
    bool event = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    walk->index++;
    if (walk->index <= walk->from || !event || is_tick(record)) return true;
    walk->bytes += record->bytes;
    walk->records++;
    return true;
}

static bool ready(bool known) {
    if (!kit_serving(&demo_root_config)) return false;
    if (!known) return true;
    return kit_tool(hostsim_now(&kit_sim), "show", "\"counter\":1") != 0 && kit_quiet();
}

static bytes_walk stored_by(request_fn request, bool known) {
    bytes_walk walk;
    memset(&walk, 0, sizeof walk);
    if (!ready(known) || !kit_stopped() || !demo_root_kit_records(add_up, &walk)) return (bytes_walk){0, 0, 0, 0};
    walk = (bytes_walk){.index = 0, .from = walk.index};
    if (!ready(known) || request(hostsim_now(&kit_sim)) == 0 || !kit_quiet() || !kit_stopped()) {
        return (bytes_walk){0, 0, 0, 0};
    }
    if (!demo_root_kit_records(add_up, &walk)) return (bytes_walk){0, 0, 0, 0};
    return walk;
}

static uint32_t list_tools(uint64_t at_ms) {
    return kit_call(at_ms, TOOLS_LIST);
}

static uint32_t initialize(uint64_t at_ms) {
    return kit_call(at_ms, INITIALIZE);
}

static uint32_t add(uint64_t at_ms) {
    return kit_tool(at_ms, "add", "\"counter\":3,\"amount\":5");
}

static uint32_t show(uint64_t at_ms) {
    return kit_tool(at_ms, "show", "\"counter\":3");
}

static uint32_t wrong(uint64_t at_ms) {
    return kit_tool(at_ms, "add", "\"counter\":3,\"amount\":1001");
}

static uint32_t elsewhere(uint64_t at_ms) {
    return demo_root_kit_post(at_ms, "/other", "caller01", TOOLS_LIST);
}

static uint32_t fetch(uint64_t at_ms) {
    return demo_root_kit_get(at_ms, "/mcp");
}

static uint32_t stranger(uint64_t at_ms) {
    return demo_root_kit_post(at_ms, NULL, NULL, TOOLS_LIST);
}

typedef struct stored_row {
    request_fn request;
    bool known;
    uint32_t records;
    uint64_t bytes;
} stored_row;

static void check_stored(ctest_t *test, const stored_row *row) {
    bytes_walk walk = stored_by(row->request, row->known);
    CHECK_EQ_U64(test, walk.bytes, row->bytes);
    CHECK_EQ_U64(test, walk.records, row->records);
}

static void check_rows(ctest_t *test, const stored_row *rows, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) check_stored(test, &rows[index]);
}

static void t_a_tools_list_stores_its_measured_bytes(ctest_t *test) {
    static const stored_row rows[] = {{list_tools, true, 6, 1688}, {initialize, true, 6, 1032}};
    check_rows(test, rows, 2);
}

static void t_a_counter_call_stores_its_measured_bytes(ctest_t *test) {
    static const stored_row rows[] = {
        {add, false, 20, 2368}, {add, true, 14, 1808}, {show, true, 14, 1696}, {wrong, true, 13, 1752}};
    check_rows(test, rows, 4);
}

static void t_a_refused_request_stores_its_measured_bytes(ctest_t *test) {
    static const stored_row rows[] = {{elsewhere, true, 6, 576}, {fetch, true, 6, 600}, {stranger, true, 5, 1512}};
    check_rows(test, rows, 3);
}

CTEST_SUITE("bytes", {"a_tools_list_stores_its_measured_bytes", t_a_tools_list_stores_its_measured_bytes},
            {"a_counter_call_stores_its_measured_bytes", t_a_counter_call_stores_its_measured_bytes},
            {"a_refused_request_stores_its_measured_bytes", t_a_refused_request_stores_its_measured_bytes})
