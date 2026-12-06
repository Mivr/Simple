#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/sync/sync_ask/src/sync_ask_glue.h"

typedef void (*sync_ask_fn)(const call_request *call, args_reader *reader, ev_out *out);

static const sync_ask_fn sync_ask_tools[SYNC_TOOL_COUNT] = {sync_ask_status, sync_ask_now};

static const char sync_ask_internal_failure[] = "Failed: the sync status is not available.";

typedef struct sync_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} sync_ask_work;

void sync_ask_answer(const sync_answered *answered, core_str_t text, ev_out *out) {
    sync_answered fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = sync_ask_emit_sync_answered(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

void sync_ask_broken(const call_request *call, ev_out *out) {
    sync_answered answered = {.call = *call, .outcome = SYNC_OUTCOME_BAD_ARGUMENTS};
    sync_ask_answer(&answered, core_str_from_cstr(sync_ask_internal_failure), out);
}

void sync_ask_refuse(const call_request *call, const args_reader *reader, ev_out *out) {
    core_str_t text = core_buf_str(reader->text);
    sync_answered answered = {.call = *call, .outcome = SYNC_OUTCOME_BAD_ARGUMENTS};
    if (text.len == 0u || core_buf_overflow(reader->text)) {
        sync_ask_broken(call, out);
        return;
    }
    sync_ask_answer(&answered, text, out);
}

static bool sync_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool sync_ask_envelope_holds(const call_request *call) {
    if (!sync_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool sync_ask_open(sync_ask_work *work, const call_request *call, const ev_view *view,
                          sync_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= SYNC_TOOL_COUNT || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void sync_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    sync_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    sync_ask_work work;
    (void)head;
    if (!sync_ask_envelope_holds(event)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || !sync_ask_open(&work, event, view, scratch)) {
        sync_ask_broken(event, out);
        return;
    }
    sync_ask_tools[event->ticket.tool](event, &work.reader, out);
}
