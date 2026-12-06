#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

typedef void (*invoices_ask_tool)(const invoices_ask_run *run);

static const invoices_ask_tool invoices_ask_tools[INVOICES_TOOLS] = {
    invoices_ask_submit_file, invoices_ask_list_files, invoices_ask_submit_reading,
    invoices_ask_list,        invoices_ask_get,        invoices_ask_correct,
    invoices_ask_link,        invoices_ask_unlink,     invoices_ask_mark};

static const char invoices_ask_internal_failure[] = "the invoice list is not available.";

typedef struct invoices_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} invoices_ask_work;

void invoices_ask_commit(ev_out *out, unsigned char *tail, const core_str_t *parts, uint8_t count) {
    unsigned char *next = tail;
    if (tail == NULL) return;
    for (uint8_t index = 0; index < count; index++) {
        if (parts[index].len > 0u) memcpy(next, parts[index].ptr, parts[index].len);
        next += parts[index].len;
    }
    ev_commit(out);
}

static void invoices_ask_closing(const call_request *call, uint8_t outcome, core_str_t text, ev_out *out) {
    invoices_answered_list listed = {.call = *call, .outcome = outcome, .text_bytes = (uint16_t)text.len};
    invoices_answered_files filed = {.call = *call, .outcome = outcome, .text_bytes = (uint16_t)text.len};
    if (call->ticket.tool >= INVOICES_ASK_FIRST_LIST) {
        invoices_ask_commit(out, invoices_ask_emit_invoices_answered_list(out, &listed, (uint32_t)text.len), &text, 1);
        return;
    }
    invoices_ask_commit(out, invoices_ask_emit_invoices_answered_files(out, &filed, (uint32_t)text.len), &text, 1);
}

static void invoices_ask_broken(const call_request *call, ev_out *out) {
    invoices_ask_closing(call, INVOICES_OUTCOME_BROKEN, core_str_from_cstr(invoices_ask_internal_failure), out);
}

bool invoices_ask_bound(const invoices_ask_run *run) {
    return run->invoices != NULL && run->ledger != NULL;
}

bool invoices_ask_settled(const invoices_ask_run *run) {
    core_str_t text = core_buf_str(run->reader->text);
    if (args_failing(run->reader) && text.len > 0u) {
        invoices_ask_closing(run->call, INVOICES_OUTCOME_BAD_ARGUMENTS, text, run->out);
        return true;
    }
    if (!args_failing(run->reader) && invoices_ask_bound(run)) return false;
    invoices_ask_broken(run->call, run->out);
    return true;
}

void invoices_ask_answer_files(const invoices_ask_run *run, invoices_answered_files *answered) {
    answered->call = *run->call;
    answered->outcome = INVOICES_OUTCOME_READ;
    invoices_ask_commit(run->out, invoices_ask_emit_invoices_answered_files(run->out, answered, 0), NULL, 0);
}

void invoices_ask_answer_list(const invoices_ask_run *run, invoices_answered_list *answered, core_str_t supplier) {
    answered->call = *run->call;
    answered->outcome = INVOICES_OUTCOME_READ;
    answered->supplier_bytes = (uint16_t)supplier.len;
    invoices_ask_commit(run->out, invoices_ask_emit_invoices_answered_list(run->out, answered, (uint32_t)supplier.len),
                        &supplier, 1);
}

static bool invoices_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool invoices_ask_envelope_holds(const call_request *call) {
    if (!invoices_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool invoices_ask_open(invoices_ask_work *work, const call_request *call, const ev_view *view,
                              invoices_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= INVOICES_TOOLS || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void invoices_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    invoices_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    invoices_ask_work work;
    invoices_ask_run run = {.call = event, .reader = &work.reader, .invoices = invoices_ask_read_invoices(view),
                            .ledger = invoices_ask_read_ledger(view), .out = out};
    (void)head;
    if (!invoices_ask_envelope_holds(event)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || !invoices_ask_open(&work, event, view, scratch)) {
        invoices_ask_broken(event, out);
        return;
    }
    invoices_ask_tools[event->ticket.tool](&run);
}
