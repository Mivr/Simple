#ifndef LIB_MOD_MCPSERVE_REPLY_SRC_REPLY_INTERNAL_H
#define LIB_MOD_MCPSERVE_REPLY_SRC_REPLY_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/mod/mcpserve/reply/src/reply_glue.h"

enum {
    REPLY_NO_SLOT = UINT16_MAX,
    REPLY_STATUS_FAILED = 500,
    REPLY_HEADER_BITS = 7,
    REPLY_STORED_PARTS = 6
};

enum { REPLY_PART_ID = 0, REPLY_PART_VERSION, REPLY_PART_METHOD, REPLY_PART_NAME, REPLY_PART_EMAIL, REPLY_PART_ARGS };

typedef struct reply_work {
    const ev_view *view;
    ev_out *out;
    reply_scratch *scratch;
    const endpoints_state *table;
    const reply_calls *calls;
    core_arena_t arena;
    core_buf_t text;
    core_buf_t body;
    core_buf_t args;
    mcpwrap_out wrap;
    uint64_t conn;
} reply_work;

typedef struct reply_stored {
    core_str_t parts[REPLY_STORED_PARTS];
} reply_stored;

typedef struct reply_verdict {
    core_str_t text;
    uint8_t is_error;
    uint8_t failed;
    uint8_t reserved[6];
} reply_verdict;

bool reply_work_open(reply_work *work, const ev_view *view, ev_out *out);
bool reply_send_answer(reply_work *work, core_str_t answer);
bool reply_send_bare(reply_work *work, uint16_t status);
bool reply_send_reply(reply_work *work, const mcpwrap_reply *reply);

bool reply_view_build(mcpwrap_server *server, const endpoints_state *table);
bool reply_text_of(const endpoints_state *table, endpoints_text span, core_str_t *text);
bool reply_position_of(const reply_work *work, const mcpserve_pending *pending, uint16_t *family, uint16_t *action);

uint32_t reply_call_of(const reply_calls *calls, uint64_t conn);
bool reply_call_sent(const reply_call *call);
bool reply_call_due(const reply_call *call, const clock_tick *tick);
bool reply_call_parts(const reply_call *call, reply_stored *stored);
bool reply_headers_damaged(uint8_t headers, uint32_t version_bytes, uint32_t method_bytes, uint32_t name_bytes);
mcp_in_t reply_request_of(uint8_t headers, const reply_stored *stored);

bool reply_answer_call(reply_work *work, const reply_call *call, const reply_verdict *verdict);

#endif
