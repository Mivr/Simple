#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/reply/src/reply_internal.h"

bool reply_answer_call(reply_work *work, const reply_call *call, const reply_verdict *verdict) {
    reply_stored stored;
    const mcpserve_pending *pending = &call->pending;
    uint16_t family = 0;
    uint16_t action = 0;
    work->conn = pending->conn;
    if (!reply_call_parts(call, &stored) ||
        reply_headers_damaged(pending->headers, pending->version_bytes, pending->method_bytes, pending->name_bytes) ||
        !reply_view_build(&work->scratch->server, work->table) ||
        !reply_position_of(work, pending, &family, &action)) {
        return reply_send_bare(work, REPLY_STATUS_FAILED);
    }
    mcpwrap_reply reply = {reply_request_of(pending->headers, &stored), stored.parts[REPLY_PART_ID], family, action,
                           verdict->is_error, verdict->failed, {0}, verdict->text};
    return reply_send_reply(work, &reply);
}
