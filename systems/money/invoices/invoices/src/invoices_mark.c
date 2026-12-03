#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

static bool invoices_mark_shape(const invoices_mark_not_invoice *mark, ev_bytes note, int64_t seconds) {
    if (mark->call.ticket.person == 0u || seconds <= 0 || mark->reserved[0] != 0u || mark->reserved[1] != 0u) return false;
    return note.len >= 1u && note.len <= INVOICES_NOTE_MAX && invoices_text_ok(note);
}

static uint8_t invoices_mark_problem(const money_invoices_slice *slice, const invoices_mark_not_invoice *mark,
                                     ev_bytes note, int64_t seconds) {
    const money_invoices_record *record;
    if (!invoices_mark_shape(mark, note, seconds)) return INVOICES_REJECT_BAD_FIELD;
    record = money_invoices_record_of(slice, mark->invoice);
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE) return INVOICES_REJECT_ALREADY_MARKED;
    if (record->paid_by != INVOICES_PAID_BY_NONE) return INVOICES_REJECT_LINKED;
    if (invoices_text_free(slice) < invoices_need(slice, mark->invoice, INVOICES_FIELD_PERSON_NOTE, note.len)) {
        return INVOICES_REJECT_TEXTS_FULL;
    }
    return INVOICES_VALID;
}

static bool invoices_emit_mark(ev_out *out, const invoices_mark_not_invoice *mark, const invoices_texts *texts) {
    invoices_marked made = {.invoice = mark->invoice, .person = mark->call.ticket.person, .note_len = mark->note_len};
    return invoices_commit_tail(out, invoices_emit_marked(out, &made, mark->note_len), texts);
}

void invoices_on_mark_not_invoice(const ev_view *view, const ev_head *head, const invoices_mark_not_invoice *event,
                                  ev_out *out) {
    const money_invoices_slice *slice = invoices_read_invoices(view);
    uint16_t lengths[1] = {event->note_len};
    invoices_texts texts = {.count = 0};
    invoices_request request = {.invoice = event->invoice, .command = INVOICES_COMMAND_MARK};
    invoices_answered_list answer;
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    if (slice == NULL || !invoices_call_holds(&event->call)) return;
    if (event->note_len <= INVOICES_NOTE_MAX && invoices_split(view, lengths, 1, &texts)) {
        problem = invoices_mark_problem(slice, event, texts.part[0], invoices_seconds(head));
    }
    if (problem == INVOICES_VALID && !invoices_emit_mark(out, event, &texts)) return;
    if (!invoices_refused(out, &request, problem)) return;
    answer = invoices_list_answer(&event->call, event->invoice, problem);
    (void)invoices_emit_answered_list(out, &answer);
}
