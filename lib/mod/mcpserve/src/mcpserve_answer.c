#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"

bool mcpserve_work_open(mcpserve_work *work, const ev_view *view, const ev_head *head, ev_out *out) {
    uint32_t bytes = 0;
    memset(work, 0, sizeof *work);
    work->moved = MCPSERVE_CALLS_MAX;
    work->view = view;
    work->out = out;
    work->head = head;
    work->scratch = ev_scratch(out, &bytes);
    work->table = mcpserve_read_table(view);
    work->calls = mcpserve_read_calls(view);
    if (work->scratch == NULL || bytes < sizeof(mcpserve_scratch)) return false;
    return work->table != NULL && work->calls != NULL;
}

static bool answer_buffers(mcpserve_work *work) {
    mcpserve_scratch *scratch = work->scratch;
    if (!core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena)) return false;
    if (!core_buf_init(&work->text, scratch->text, sizeof scratch->text)) return false;
    if (!core_buf_init(&work->body, scratch->body, sizeof scratch->body)) return false;
    return core_buf_init(&work->args, scratch->args, sizeof scratch->args);
}

bool mcpserve_work_fresh(mcpserve_work *work) {
    if (!answer_buffers(work) || !core_buf_init(&work->id_text, work->scratch->answer, MCPSERVE_ID_ROOM)) return false;
    work->wrap = (mcpwrap_out){&work->arena, &work->text, &work->body, &work->args, &work->id_text, {0, false}, 0, 0,
                               0, 0};
    return true;
}

bool mcpserve_send_answer(mcpserve_work *work, core_str_t answer) {
    uint32_t total = answer.len <= MCPSERVE_ANSWER_BYTES ? (uint32_t)answer.len : 0u;
    uint32_t offset = 0;
    do {
        uint32_t bytes = total - offset < MCPSERVE_PART_BYTES ? total - offset : MCPSERVE_PART_BYTES;
        http_send part = {.conn = work->conn, .offset = offset, .total = total, .bytes = bytes,
                          .last = offset + bytes == total ? 1u : 0u};
        unsigned char *tail = mcpserve_emit_send(work->out, &part, bytes);
        if (tail == NULL) return false;
        if (bytes > 0u) memcpy(tail, answer.ptr + offset, bytes);
        ev_commit(work->out);
        offset += bytes;
    } while (offset < total);
    return true;
}

bool mcpserve_send_bare(mcpserve_work *work, uint16_t status) {
    core_buf_t answer;
    if (!core_buf_init(&answer, work->scratch->answer, sizeof work->scratch->answer)) return false;
    return httproute_write_bare(status, 0, &answer) && mcpserve_send_answer(work, core_buf_str(&answer));
}

bool mcpserve_send_routed(mcpserve_work *work) {
    core_buf_t answer;
    bool written = false;
    if (!core_buf_init(&answer, work->scratch->answer, sizeof work->scratch->answer)) return false;
    if (work->wrap.status.has_body) {
        written = httproute_write_json(work->wrap.status.status, core_buf_str(&work->body), &answer);
    } else {
        written = httproute_write_bare(work->wrap.status.status, 0, &answer);
    }
    if (written) return mcpserve_send_answer(work, core_buf_str(&answer));
    return mcpserve_send_bare(work, MCPSERVE_STATUS_FAILED);
}

bool mcpserve_send_reply(mcpserve_work *work, const mcpwrap_reply *reply) {
    if (!answer_buffers(work)) return false;
    work->wrap = (mcpwrap_out){&work->arena, &work->text, &work->body, &work->args, NULL, {0, false}, 0, 0, 0, 0};
    if (!mcpwrap_answer(&work->scratch->server, reply, &work->wrap)) return mcpserve_send_bare(work, MCPSERVE_STATUS_FAILED);
    return mcpserve_send_routed(work);
}
