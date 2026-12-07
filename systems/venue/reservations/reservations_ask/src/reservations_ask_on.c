#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/reservations/reservations_ask/src/reservations_ask_glue.h"

typedef void (*reservations_ask_fn)(const reservations_ask_run *run);

static const reservations_ask_fn reservations_ask_tools[RESERVATIONS_TOOL_COUNT] = {
    reservations_ask_list,   reservations_ask_get,       reservations_ask_update,
    reservations_ask_cancel, reservations_ask_reinstate, reservations_ask_book};

static const char reservations_ask_internal_failure[] = "the reservations are not available";

typedef struct reservations_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} reservations_ask_work;

void reservations_ask_answer(const reservations_answered *answered, core_str_t text, ev_out *out) {
    reservations_answered fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = reservations_ask_emit_reservations_answered(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

void reservations_ask_broken(const call_request *call, ev_out *out) {
    reservations_answered answered = {.call = *call, .outcome = RESERVATIONS_OUTCOME_REFUSED};
    reservations_ask_answer(&answered, core_str_from_cstr(reservations_ask_internal_failure), out);
}

void reservations_ask_refuse(const reservations_ask_run *run) {
    reservations_answered answered = {.call = *run->call, .outcome = RESERVATIONS_OUTCOME_BAD_ARGUMENTS};
    reservations_ask_answer(&answered, core_buf_str(run->reader->text), run->out);
}

void reservations_ask_read(const reservations_ask_run *run, reservations_answered *answered) {
    answered->call = *run->call;
    answered->outcome = RESERVATIONS_OUTCOME_READ;
    reservations_ask_answer(answered, (core_str_t){NULL, 0}, run->out);
}

static bool reservations_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool reservations_ask_envelope_holds(const call_request *call) {
    if (!reservations_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool reservations_ask_open(reservations_ask_work *work, const call_request *call, const ev_view *view,
                                  reservations_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= RESERVATIONS_TOOL_COUNT || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void reservations_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    reservations_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    reservations_ask_work work;
    reservations_ask_run run = {.call = event, .reader = &work.reader, .book = reservations_ask_read_book(view),
                                .calendar = reservations_ask_read_calendar(view), .out = out};
    (void)head;
    if (!reservations_ask_envelope_holds(event)) return;
    if (run.book == NULL || run.calendar == NULL || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !reservations_ask_open(&work, event, view, scratch)) {
        reservations_ask_broken(event, out);
        return;
    }
    reservations_ask_tools[event->ticket.tool](&run);
}
