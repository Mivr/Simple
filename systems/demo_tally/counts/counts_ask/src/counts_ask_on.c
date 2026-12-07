#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/demo_tally/counts/counts_ask/src/counts_ask_glue.h"

typedef void (*counts_ask_tool_fn)(const call_request *call, args_reader *reader, ev_out *out);

static const counts_ask_tool_fn counts_ask_tools[COUNTS_TOOL_COUNT] = {counts_ask_tool_add, counts_ask_tool_show};

void counts_ask_broken(const call_request *call, ev_out *out) {
    counts_answered answered = {.call = *call, .outcome = COUNTS_OUTCOME_BROKEN};
    if (counts_ask_emit_counts_answered(out, &answered, 0) != NULL) ev_commit(out);
}

void counts_ask_refuse(const call_request *call, const args_reader *reader, ev_out *out) {
    core_str_t text = core_buf_str(reader->text);
    counts_answered answered = {.call = *call, .outcome = COUNTS_OUTCOME_BAD_ARGUMENTS, .text_bytes = (uint16_t)text.len};
    unsigned char *tail = counts_ask_emit_counts_answered(out, &answered, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static bool counts_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool counts_ask_envelope_holds(const call_request *call) {
    if (!counts_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

typedef struct counts_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} counts_ask_work;

static bool counts_ask_open(counts_ask_work *work, const call_request *call, const ev_view *view, counts_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= COUNTS_TOOL_COUNT || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

void counts_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    counts_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    counts_ask_work work;
    (void)head;
    if (!counts_ask_envelope_holds(event)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || !counts_ask_open(&work, event, view, scratch)) {
        counts_ask_broken(event, out);
        return;
    }
    counts_ask_tools[event->ticket.tool](event, &work.reader, out);
}
