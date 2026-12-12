#ifndef LIB_MOD_MCPSERVE_SRC_MCPSERVE_INTERNAL_H
#define LIB_MOD_MCPSERVE_SRC_MCPSERVE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/mod/mcpserve/src/mcpserve_glue.h"

enum {
    MCPSERVE_NO_SLOT = UINT16_MAX,
    MCPSERVE_ID_ROOM = MCPWRAP_ID_MAX + 2,
    MCPSERVE_STATUS_FORBIDDEN = 403,
    MCPSERVE_STATUS_FAILED = 500,
    MCPSERVE_HEADER_BITS = 7,
    MCPSERVE_STORED_PARTS = 6
};

enum { MCPSERVE_PART_ID = 0, MCPSERVE_PART_VERSION, MCPSERVE_PART_METHOD, MCPSERVE_PART_NAME, MCPSERVE_PART_EMAIL,
       MCPSERVE_PART_ARGS };

typedef struct mcpserve_work {
    const ev_view *view;
    ev_out *out;
    const ev_head *head;
    mcpserve_scratch *scratch;
    const endpoints_state *table;
    const mcpserve_calls *calls;
    core_arena_t arena;
    core_buf_t text;
    core_buf_t body;
    core_buf_t args;
    core_buf_t id_text;
    mcpwrap_out wrap;
    uint64_t conn;
    uint32_t moved_calls;
    uint32_t sent_calls;
    uint8_t opened;
} mcpserve_work;

typedef struct mcpserve_parts {
    core_str_t path;
    core_str_t kid;
    core_str_t email;
    core_str_t claim;
    core_str_t version;
    core_str_t method;
    core_str_t name;
    core_str_t body;
} mcpserve_parts;

typedef struct mcpserve_stored {
    core_str_t parts[MCPSERVE_STORED_PARTS];
} mcpserve_stored;

typedef struct mcpserve_dispatch {
    uint64_t conn;
    uint32_t person;
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    core_str_t args;
} mcpserve_dispatch;

bool mcpserve_work_open(mcpserve_work *work, const ev_view *view, const ev_head *head, ev_out *out);
bool mcpserve_work_fresh(mcpserve_work *work);

bool mcpserve_view_build(mcpwrap_server *server, const endpoints_state *table);
bool mcpserve_text_of(const endpoints_state *table, endpoints_text span, core_str_t *text);
uint16_t mcpserve_tool_slot(const mcpserve_work *work);
uint16_t mcpserve_family_slot(const mcpserve_work *work);
uint16_t mcpserve_action_slot(const mcpserve_work *work, uint16_t family_slot);
bool mcpserve_position_of(const mcpserve_work *work, const mcpserve_pending *pending, uint16_t *family, uint16_t *action);

bool mcpserve_parts_of(const http_received *event, const unsigned char *tail, uint32_t tail_bytes, mcpserve_parts *parts);
bool mcpserve_headers_damaged(uint8_t headers, uint32_t version_bytes, uint32_t method_bytes, uint32_t name_bytes);
mcp_in_t mcpserve_request_of(uint8_t headers, const mcpserve_parts *parts);
bool mcpserve_serves(const endpoints_state *table, core_str_t path, uint8_t verb);

bool mcpserve_send_answer(mcpserve_work *work, core_str_t answer);
bool mcpserve_send_bare(mcpserve_work *work, uint16_t status);
bool mcpserve_send_routed(mcpserve_work *work);
bool mcpserve_send_reply(mcpserve_work *work, const mcpwrap_reply *reply);

uint32_t mcpserve_call_of(const mcpserve_calls *calls, uint64_t conn);
uint32_t mcpserve_call_free(const mcpserve_calls *calls);
bool mcpserve_call_waits(const mcpserve_call *call);
bool mcpserve_call_ends_at(const mcpserve_call *call, const clock_tick *tick);
uint32_t mcpserve_left_after(uint32_t left_s, uint32_t missed);
bool mcpserve_call_parts(const mcpserve_call *call, mcpserve_stored *stored);
bool mcpserve_pending_sound(const mcpserve_pending *event, uint32_t tail_bytes);
uint32_t mcpserve_parked_next(const mcpserve_calls *calls, uint64_t after_seq);
bool mcpserve_parked_email(const mcpserve_call *call, core_str_t *email);

typedef struct mcpserve_taking {
    const http_received *event;
    const mcpserve_parts *parts;
    const mcp_in_t *request;
    uint16_t tool;
    uint16_t family;
    uint16_t action;
    uint8_t reader;
    uint8_t caller;
    core_str_t email;
} mcpserve_taking;

void mcpserve_answer_taking(mcpserve_work *work, const mcpserve_taking *call, uint8_t failed, core_str_t text);
void mcpserve_send_now(mcpserve_work *work, const mcpserve_taking *call, uint32_t person);
void mcpserve_park(mcpserve_work *work, const mcpserve_taking *call);

bool mcpserve_dispatch_possible(const mcpserve_work *work, const mcpserve_dispatch *dispatch);
bool mcpserve_emit_envelope(mcpserve_work *work, const mcpserve_dispatch *dispatch);
bool mcpserve_emit_call(mcpserve_work *work, const mcpserve_pending *pending, const core_str_t *parts);

void mcpserve_take_call(mcpserve_work *work, const http_received *event, const mcpserve_parts *parts,
                        const mcp_in_t *request);
bool mcpserve_answer_stored(mcpserve_work *work, const mcpserve_call *call, uint8_t failed, core_str_t text);
void mcpserve_resume(mcpserve_work *work, uint32_t index, uint32_t person);
void mcpserve_post_opened(const mcpserve_work *work);
void mcpserve_post_known(const mcpserve_work *work, core_str_t email);
void mcpserve_post_tick(const mcpserve_work *work, const clock_tick *tick);
uint32_t mcpserve_person_of(const mcpserve_directory *directory, core_str_t email);

#endif
