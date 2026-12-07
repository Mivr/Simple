#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/notify/notify_ask/src/notify_ask_glue.h"

typedef void (*notify_ask_fn)(const notify_ask_run *run);

static const notify_ask_fn notify_ask_tools[NOTIFY_ASK_TOOLS] = {notify_ask_list, notify_ask_mark};

static const char notify_ask_internal_failure[] = "notifications are not available.";

typedef struct notify_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} notify_ask_work;

static void notify_ask_answer(const notify_answered *answered, core_str_t text, ev_out *out) {
    notify_answered fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = notify_ask_emit_notify_answered(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

void notify_ask_broken(const call_request *call, ev_out *out) {
    notify_answered answered = {.call = *call, .outcome = NOTIFY_OUTCOME_REFUSED};
    notify_ask_answer(&answered, core_str_from_cstr(notify_ask_internal_failure), out);
}

void notify_ask_refuse(const notify_ask_run *run) {
    notify_answered answered = {.call = *run->call, .outcome = NOTIFY_OUTCOME_BAD_ARGUMENTS};
    notify_ask_answer(&answered, core_buf_str(run->reader->text), run->out);
}

void notify_ask_read(const notify_ask_run *run, notify_answered *answered) {
    answered->call = *run->call;
    answered->outcome = NOTIFY_OUTCOME_READ;
    notify_ask_answer(answered, (core_str_t){NULL, 0}, run->out);
}

static bool notify_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool notify_ask_address_is_own(const ev_view *view, const call_request *call) {
    uint32_t system = call->address.system;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return call->address.slot == NOTIFY_ASK_TABLE_SLOT;
}

static bool notify_ask_open(notify_ask_work *work, const call_request *call, const ev_view *view,
                            notify_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= NOTIFY_ASK_TOOLS || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void notify_ask_on_call_request(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    notify_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    notify_ask_work work;
    notify_ask_run run = {.call = event, .reader = &work.reader, .list = notify_ask_read_list(view), .out = out};
    (void)head;
    if (!notify_ask_ticket_holds(event) || event->args_bytes > CALL_ARGS_MAX) return;
    if (!notify_ask_address_is_own(view, event)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || !notify_ask_open(&work, event, view, scratch)) {
        notify_ask_broken(event, out);
        return;
    }
    notify_ask_tools[event->ticket.tool](&run);
}
