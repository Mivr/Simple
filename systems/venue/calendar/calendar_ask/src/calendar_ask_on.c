#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/calendar/calendar_ask/src/calendar_ask_glue.h"

typedef void (*calendar_ask_fn)(const calendar_ask_run *run);

static const calendar_ask_fn calendar_ask_tools[CALENDAR_TOOLS] = {calendar_ask_upcoming, calendar_ask_find,
                                                                   calendar_ask_series};

static const char calendar_ask_internal_failure[] = "the calendar is not available";

typedef struct calendar_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} calendar_ask_work;

static void calendar_ask_answer(const calendar_answered *answered, core_str_t text, ev_out *out) {
    calendar_answered fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = calendar_ask_emit_calendar_answered(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void calendar_ask_broken(const call_request *call, ev_out *out) {
    calendar_answered answered = {.call = *call, .outcome = CALENDAR_OUTCOME_BROKEN};
    calendar_ask_answer(&answered, core_str_from_cstr(calendar_ask_internal_failure), out);
}

void calendar_ask_refuse(const calendar_ask_run *run) {
    calendar_answered answered = {.call = *run->call, .outcome = CALENDAR_OUTCOME_BAD_ARGUMENTS};
    calendar_ask_answer(&answered, core_buf_str(run->reader->text), run->out);
}

void calendar_ask_read(const calendar_ask_run *run, calendar_answered *answered) {
    answered->call = *run->call;
    calendar_ask_answer(answered, (core_str_t){NULL, 0}, run->out);
}

static bool calendar_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool calendar_ask_envelope_holds(const call_request *call) {
    if (!calendar_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool calendar_ask_open(calendar_ask_work *work, const call_request *call, const ev_view *view,
                              calendar_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= CALENDAR_TOOLS || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void calendar_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    calendar_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    calendar_ask_work work;
    calendar_ask_run run = {.call = event, .reader = &work.reader, .calendar = calendar_ask_read_calendar(view),
                            .out = out};
    (void)head;
    if (!calendar_ask_envelope_holds(event)) return;
    if (run.calendar == NULL || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !calendar_ask_open(&work, event, view, scratch)) {
        calendar_ask_broken(event, out);
        return;
    }
    calendar_ask_tools[event->ticket.tool](&run);
}
