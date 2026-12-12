#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/src/signin_glue.h"
#include "lib/mod/signin/src/signin_rules.h"

typedef struct signin_request {
    caller_check check;
    core_str_t kid;
} signin_request;

static void ask_for_keys(const caller_check *check, ev_out *out) {
    signin_keys_wanted wanted;
    uint8_t reason = signin_wanted_reason(check);
    if (reason == 0u) return;
    memset(&wanted, 0, sizeof wanted);
    wanted.reason = reason;
    (void)signin_emit_keys_wanted(out, &wanted);
}

static void say_line(const signin_line_input *input, ev_out *out) {
    uint32_t bytes = 0;
    signin_scratch *scratch = ev_scratch(out, &bytes);
    core_buf_t line;
    io_line fixed;
    unsigned char *tail;
    if (scratch == NULL || bytes < sizeof *scratch) return;
    if (!core_buf_init(&line, scratch->line, sizeof scratch->line) || !signin_line_write(input, &line)) return;
    memset(&fixed, 0, sizeof fixed);
    fixed.bytes = (uint16_t)core_buf_len(&line);
    fixed.stream = IO_STREAM_ERROR;
    tail = signin_emit_line(out, &fixed, fixed.bytes);
    if (tail == NULL) return;
    memcpy(tail, scratch->line, fixed.bytes);
    ev_commit(out);
}

static void answer(const ev_view *view, const ev_head *head, const signin_request *request, ev_out *out) {
    const signin_limiter *held = signin_read_limiter(view);
    signin_limiter limiter;
    signin_line_input input = {.check = &request->check, .kid = request->kid, .time_us = head->time_us};
    ask_for_keys(&request->check, out);
    if (held == NULL || !signin_logged(&request->check)) return;
    limiter = *held;
    if (signin_limiter_take(&limiter, &input.suppressed)) say_line(&input, out);
}

void signin_on_received(const ev_view *view, const ev_head *head, const http_received *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    signin_request request = {.check = event->check};
    request.kid = signin_part(tail, tail_bytes, event->path_bytes, event->kid_bytes);
    answer(view, head, &request, out);
    signin_post_request(view, &request.check, out);
}

void signin_on_refused(const ev_view *view, const ev_head *head, const http_refused *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    signin_request request = {.check = event->check};
    request.kid = signin_part(tail, tail_bytes, event->path_bytes, event->kid_bytes);
    answer(view, head, &request, out);
    signin_post_request(view, &request.check, out);
}
