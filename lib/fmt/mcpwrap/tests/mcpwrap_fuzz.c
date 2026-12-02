#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

enum { HEAD_BYTES = 2, SEED_COUNT = 8, VERSION_COUNT = 6, MCP_NAMES = 4 };

static const char *const versions[VERSION_COUNT] = {NULL, "2025-03-26", "2025-06-18", "2025-11-25", "2026-07-28", "x"};
static const char *const methods[MCP_NAMES] = {NULL, "tools/call", "tools/list", "ping"};
static const char *const names[MCP_NAMES] = {NULL, "people", "=?base64?cGVvcGxl?=", "sync"};

static const char *const seeds[SEED_COUNT] = {
    "\x00\x00{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
    "{\"action\":\"add\",\"name\":\"Bo\"}}}",
    "\x00\x2c{\"jsonrpc\":\"2.0\",\"id\":\"m\",\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":"
    "{\"action\":\"remove\"},\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
    "\"io.modelcontextprotocol/clientCapabilities\":{}}}}",
    "\x00\x00{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}",
    "\x00\x00{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":"
    "{\"action\":\"status\",\"size\":30,\"fill\":\"\\n\"}}}",
    "\x00\x00{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"get_status\"}}",
    "\x01\x00" "7\nAdded.",
    "\x01\x31\"r\"\nrefused text",
    "\x01\xc6" "12\n\xff",
};

static bool seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void compare_both_passes(const uint8_t *data, size_t size) {
    uint8_t picks = data[1];
    mcp_in_t request = wrapkit_in(versions[picks % VERSION_COUNT], methods[(picks >> 3) % MCP_NAMES],
                                  names[(picks >> 5) % MCP_NAMES], NULL);
    request.body = (core_str_t){(const char *)data + HEAD_BYTES, size - HEAD_BYTES};
    require(wrapkit_compare(&request) != WRAPKIT_DIFFERENT);
}

static mcpwrap_reply reply_of(const uint8_t *data, size_t size) {
    mcpwrap_reply reply;
    const char *rest = (const char *)data + HEAD_BYTES;
    size_t length = size - HEAD_BYTES;
    const char *line = memchr(rest, '\n', length);
    size_t id_length = line == NULL ? length : (size_t)(line - rest);
    memset(&reply, 0, sizeof reply);
    reply.headers = wrapkit_in(versions[(data[1] >> 6) * 2 % VERSION_COUNT], data[1] >> 7 ? "tools/call" : NULL,
                               names[(data[1] >> 5) % MCP_NAMES], NULL);
    reply.id_text = (core_str_t){rest, id_length};
    reply.text = line == NULL ? (core_str_t){NULL, 0} : (core_str_t){line + 1, length - id_length - 1u};
    reply.family = (uint16_t)(data[1] % 4u);
    reply.action = (uint16_t)((data[1] >> 2) % 4u);
    reply.is_error = (uint8_t)((data[1] >> 4) & 1u);
    reply.failed = (uint8_t)((data[1] >> 5) & 1u);
    return reply;
}

static void answer_any_reply(const uint8_t *data, size_t size) {
    mcpwrap_reply reply = reply_of(data, size);
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    require(used != NULL);
    bool answered = mcpwrap_answer(wrapkit_view(), &reply, &used->out);
    require(core_arena_used(&used->arena) == 0);
    if (!answered) {
        require(used->out.status.status == 500 && !used->out.status.has_body && core_buf_len(&used->body) == 0);
        return;
    }
    require(used->out.status.has_body && core_buf_len(&used->body) > 0);
    require(used->out.status.status == 200 || used->out.status.status == 500);
}

static void run_one(const uint8_t *data, size_t size) {
    if (size < HEAD_BYTES) {
        return;
    }
    if ((data[0] & 1u) == 0) {
        compare_both_passes(data, size);
    } else {
        answer_any_reply(data, size);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!seeded) {
        for (size_t index = 0; index < SEED_COUNT; index++) {
            run_one((const uint8_t *)seeds[index], HEAD_BYTES + strlen(seeds[index] + HEAD_BYTES));
        }
        seeded = true;
    }
    run_one(data, size);
    return 0;
}
