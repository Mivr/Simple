#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthend/src/monthend_glue.h"

static ev_bytes text_of(const char *text, uint32_t length, uint32_t capacity) {
    ev_bytes bytes = {.bytes = (const unsigned char *)text, .len = length < capacity ? length : capacity};
    return bytes;
}

static uint8_t within(uint8_t value, uint8_t most) {
    return value <= most ? value : 0u;
}

static books_answered confirm_answer(const books_monthend_confirm *event) {
    books_answered answered = {.checklist_item = within(event->item, BOOKS_ITEM_PACKAGE_SENT),
                               .mark = within(event->action, BOOKS_MARK_WITHDRAW),
                               .mark_subject = within(event->subject, BOOKS_ACCOUNTS_MAX),
                               .report = within(event->report, BOOKS_REPORT_VAT)};
    return answered;
}

static bool confirm_shape_valid(const books_monthend_confirm *event) {
    if (!monthend_all_zero(event->reserved, sizeof event->reserved)) return false;
    return event->note_len <= MONTHEND_NOTE_BYTES &&
           monthend_text_length(event->note, sizeof event->note) == event->note_len;
}

static books_monthend_marked mark_of(const books_monthend_confirm *event) {
    books_monthend_marked mark;
    memset(&mark, 0, sizeof mark);
    mark.month_day = event->month_day;
    mark.item = event->item;
    mark.action = event->action;
    mark.subject = event->subject;
    mark.report = event->report;
    mark.person = event->call.ticket.person;
    memcpy(mark.note, event->note, sizeof mark.note);
    return mark;
}

static uint8_t withdrawn_action(const monthend_months *months, const books_monthend_marked *mark) {
    const monthend_mark_row *held = monthend_mark_of(months, mark);
    return mark->action == BOOKS_MARK_WITHDRAW && held != NULL ? held->action : 0u;
}

static void answer_decision(ev_out *out, const monthend_asked *asked, books_answered *answered, uint8_t decision) {
    if (decision == MONTHEND_SAME) {
        answered->outcome = BOOKS_OUTCOME_UNCHANGED;
        (void)monthend_answer(out, asked, answered);
    } else if (decision != MONTHEND_EMIT) {
        answered->what = 0;
        (void)monthend_refuse(out, asked, answered, decision);
    } else {
        answered->outcome = BOOKS_OUTCOME_DONE;
        (void)monthend_answer(out, asked, answered);
    }
}

void monthend_on_confirm(const ev_view *view, const ev_head *head, const books_monthend_confirm *event, ev_out *out) {
    const monthend_months *months = monthend_read_months(view);
    books_monthend_marked mark = mark_of(event);
    monthend_asked asked = {.call = &event->call, .request = BOOKS_REQUEST_MONTHEND_CONFIRM,
                            .answer_kind = BOOKS_ANSWERED_STATUS, .month_day = event->month_day, .item = event->item,
                            .text = text_of(event->note, event->note_len, MONTHEND_NOTE_BYTES)};
    books_answered answered = confirm_answer(event);
    uint8_t decision;
    if (months == NULL || !monthend_call_holds(&event->call)) return;
    decision = BOOKS_MONTHEND_REJECT_BAD_FIELD;
    if (confirm_shape_valid(event)) decision = monthend_mark_check(months, &mark, monthend_seconds(head));
    answered.what = withdrawn_action(months, &mark);
    if (decision == MONTHEND_EMIT && !monthend_emit_books_monthend_marked(out, &mark)) return;
    answer_decision(out, &asked, &answered, decision);
}

static books_monthend_class_set class_of_request(const books_monthend_set_supplier_class *event) {
    books_monthend_class_set entry;
    memset(&entry, 0, sizeof entry);
    memcpy(entry.eik, event->eik, sizeof entry.eik);
    entry.supplier_class = event->supplier_class;
    entry.person = event->call.ticket.person;
    return entry;
}

static uint8_t class_decision(const monthend_months *months, const books_monthend_set_supplier_class *event,
                              const books_monthend_class_set *entry) {
    if (event->reserved != 0u || monthend_text_length(event->eik, sizeof event->eik) != event->eik_len) {
        return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    }
    return monthend_class_check(months, entry);
}

void monthend_on_set_supplier_class(const ev_view *view, const ev_head *head,
                                    const books_monthend_set_supplier_class *event, ev_out *out) {
    const monthend_months *months = monthend_read_months(view);
    books_monthend_class_set entry = class_of_request(event);
    monthend_asked asked = {.call = &event->call, .request = BOOKS_REQUEST_MONTHEND_SET_SUPPLIER_CLASS,
                            .answer_kind = BOOKS_ANSWERED_PNL,
                            .text = text_of(event->eik, event->eik_len, MONTHEND_EIK_BYTES)};
    books_answered answered = {.supplier_class = within(event->supplier_class, BOOKS_CLASS_MAX)};
    uint8_t decision;
    (void)head;
    if (months == NULL || !monthend_call_holds(&event->call)) return;
    decision = class_decision(months, event, &entry);
    if (decision == MONTHEND_EMIT && !monthend_emit_books_monthend_class_set(out, &entry)) return;
    answer_decision(out, &asked, &answered, decision);
}

static books_monthend_reopened reopened_of(const books_monthend_reopen *event) {
    books_monthend_reopened reopen;
    memset(&reopen, 0, sizeof reopen);
    reopen.month_day = event->month_day;
    reopen.person = event->call.ticket.person;
    memcpy(reopen.note, event->reason, sizeof reopen.note);
    return reopen;
}

static uint8_t reopen_decision(const monthend_months *months, const books_monthend_reopen *event, int64_t seconds) {
    books_monthend_reopened reopen = reopened_of(event);
    if (!monthend_all_zero(event->reserved, sizeof event->reserved) ||
        monthend_text_length(event->reason, sizeof event->reason) != event->reason_len) {
        return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    }
    return monthend_reopen_check(months, &reopen, seconds);
}

static uint32_t reopens_after(const monthend_months *months, int32_t month_day, uint8_t decision) {
    const monthend_month_row *month = monthend_month_of(months, month_day);
    uint32_t reopens = month == NULL ? 0u : month->reopens;
    return decision == MONTHEND_EMIT && reopens < UINT8_MAX ? reopens + 1u : reopens;
}

void monthend_on_reopen(const ev_view *view, const ev_head *head, const books_monthend_reopen *event, ev_out *out) {
    const monthend_months *months = monthend_read_months(view);
    books_monthend_reopened reopen = reopened_of(event);
    monthend_asked asked = {.call = &event->call, .request = BOOKS_REQUEST_MONTHEND_REOPEN,
                            .answer_kind = BOOKS_ANSWERED_STATUS, .month_day = event->month_day,
                            .text = text_of(event->reason, event->reason_len, MONTHEND_REOPEN_NOTE_BYTES)};
    books_answered answered = {0};
    uint8_t decision;
    if (months == NULL || !monthend_call_holds(&event->call)) return;
    decision = reopen_decision(months, event, monthend_seconds(head));
    answered.reopens = reopens_after(months, event->month_day, decision);
    if (decision == MONTHEND_EMIT && !monthend_emit_books_monthend_reopened(out, &reopen)) return;
    answer_decision(out, &asked, &answered, decision);
}
