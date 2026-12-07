#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/feedback_ask/src/feedback_ask_glue.h"

typedef void (*feedback_ask_fn)(const feedback_ask_run *run);

static const feedback_ask_fn feedback_ask_tools[FEEDBACK_TOOLS] = {
    feedback_ask_feature, feedback_ask_bug,  feedback_ask_list,     feedback_ask_get,
    feedback_ask_comment, feedback_ask_edit, feedback_ask_withdraw, feedback_ask_status};

static const char feedback_ask_internal_failure[] = "the requests are not available";

typedef struct feedback_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} feedback_ask_work;

static void feedback_ask_answer(const feedback_answered *answered, core_str_t text, ev_out *out) {
    feedback_answered fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = feedback_ask_emit_feedback_answered(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void feedback_ask_broken(const call_request *call, ev_out *out) {
    feedback_answered answered = {.call = *call, .outcome = FEEDBACK_OUTCOME_REFUSED};
    feedback_ask_answer(&answered, core_str_from_cstr(feedback_ask_internal_failure), out);
}

void feedback_ask_refuse(const feedback_ask_run *run) {
    feedback_answered answered = {.call = *run->call, .outcome = FEEDBACK_OUTCOME_BAD_ARGUMENTS};
    feedback_ask_answer(&answered, core_buf_str(run->reader->text), run->out);
}

bool feedback_ask_settled(const feedback_ask_run *run, uint32_t request, uint32_t duplicate_of) {
    feedback_answered answered = {.call = *run->call, .request = request, .duplicate_of = duplicate_of,
                                  .outcome = FEEDBACK_OUTCOME_REFUSED, .reason = FEEDBACK_REJECT_NOBODY};
    if (args_failing(run->reader)) {
        feedback_ask_refuse(run);
        return true;
    }
    if (run->call->ticket.person != 0u) return false;
    feedback_ask_answer(&answered, (core_str_t){NULL, 0}, run->out);
    return true;
}

void feedback_ask_answer_read(const feedback_ask_run *run, feedback_answered *answered) {
    answered->call = *run->call;
    answered->outcome = FEEDBACK_OUTCOME_READ;
    feedback_ask_answer(answered, (core_str_t){NULL, 0}, run->out);
}

static bool feedback_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool feedback_ask_envelope_holds(const call_request *call) {
    if (!feedback_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool feedback_ask_open(feedback_ask_work *work, const call_request *call, const ev_view *view,
                              feedback_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= FEEDBACK_TOOLS || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void feedback_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    feedback_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    feedback_ask_work work;
    feedback_ask_run run = {.call = event, .reader = &work.reader, .book = feedback_ask_read_book(view), .out = out};
    (void)head;
    if (!feedback_ask_envelope_holds(event)) return;
    if (run.book == NULL || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !feedback_ask_open(&work, event, view, scratch)) {
        feedback_ask_broken(event, out);
        return;
    }
    feedback_ask_tools[event->ticket.tool](&run);
}
