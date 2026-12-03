#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

bool fiscal_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

void fiscal_count_rejected(fiscal_book *book) {
    if (book->n_rejected < UINT32_MAX) book->n_rejected++;
}

static uint8_t within(uint8_t value, uint8_t high) {
    return value <= high ? value : 0;
}

bool fiscal_answer(ev_out *out, const fiscal_asked *asked, uint8_t outcome, uint8_t reason) {
    books_answered answered;
    unsigned char *tail;
    memset(&answered, 0, sizeof answered);
    answered.call = *asked->call;
    answered.outcome = outcome;
    answered.reason = reason;
    answered.added = asked->added;
    answered.device = within(asked->device, BOOKS_DEVICES_MAX);
    answered.report = within(asked->kind, BOOKS_REPORT_VAT);
    answered.report_source = within(asked->source, BOOKS_REPORT_ZSUM);
    answered.month_day = asked->month_day >= 0 && asked->month_day <= BOOKS_DAY_MAX ? asked->month_day : 0;
    tail = fiscal_emit_answered(out, &answered, 0);
    if (tail == NULL) return false;
    ev_commit(out);
    return true;
}

bool fiscal_refuse(ev_out *out, const fiscal_asked *asked, uint16_t request, uint8_t reason) {
    books_fiscal_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.month_day = asked->month_day;
    rejected.request = request;
    rejected.device = asked->device;
    rejected.kind = asked->kind;
    rejected.source = asked->source;
    rejected.reason = reason;
    if (!fiscal_emit_rejected(out, &rejected)) return false;
    return fiscal_answer(out, asked, BOOKS_OUTCOME_REFUSED, reason);
}

void fiscal_book_on_rejected(fiscal_book *book, const ev_head *head, const books_fiscal_rejected *event) {
    (void)head;
    (void)event;
    fiscal_count_rejected(book);
}

static void mark_month(fiscal_book *book, int32_t month_day, bool closed) {
    int32_t index = fiscal_month_index(month_day);
    uint64_t bit;
    if (index < 0) return;
    bit = (uint64_t)1u << ((uint32_t)index % 64u);
    if (closed) {
        book->closed[(uint32_t)index / 64u] |= bit;
    } else {
        book->closed[(uint32_t)index / 64u] &= ~bit;
    }
}

void fiscal_book_on_closed(fiscal_book *book, const ev_head *head, const books_monthend_closed *event) {
    (void)head;
    mark_month(book, event->month_day, true);
}

void fiscal_book_on_reopened(fiscal_book *book, const ev_head *head, const books_monthend_reopened *event) {
    (void)head;
    mark_month(book, event->month_day, false);
}
