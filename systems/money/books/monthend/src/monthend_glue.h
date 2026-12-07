#ifndef SYSTEMS_MONEY_BOOKS_MONTHEND_SRC_MONTHEND_GLUE_H
#define SYSTEMS_MONEY_BOOKS_MONTHEND_SRC_MONTHEND_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/books/monthend/monthend.h"

enum { MONTHEND_US_PER_SECOND = 1000000 };

typedef struct monthend_asked {
    const call_request *call;
    uint16_t request;
    uint16_t answer_kind;
    int32_t month_day;
    uint8_t item;
    ev_bytes text;
} monthend_asked;

const monthend_months *monthend_read_months(const ev_view *view);

bool monthend_emit_books_monthend_marked(ev_out *out, const books_monthend_marked *event);
bool monthend_emit_books_monthend_reopened(ev_out *out, const books_monthend_reopened *event);
bool monthend_emit_books_monthend_class_set(ev_out *out, const books_monthend_class_set *event);
bool monthend_emit_books_monthend_rejected(ev_out *out, const books_monthend_rejected *event);
unsigned char *monthend_emit_books_answered_status(ev_out *out, const books_answered *event, uint32_t tail_bytes);
unsigned char *monthend_emit_books_answered_pnl(ev_out *out, const books_answered *event, uint32_t tail_bytes);

void monthend_on_confirm(const ev_view *view, const ev_head *head, const books_monthend_confirm *event,
                                  ev_out *out);
void monthend_on_set_supplier_class(const ev_view *view, const ev_head *head,
                                             const books_monthend_set_supplier_class *event, ev_out *out);
void monthend_on_reopen(const ev_view *view, const ev_head *head, const books_monthend_reopen *event,
                                 ev_out *out);
void monthend_months_on_marked(monthend_months *months, const ev_head *head, const books_monthend_marked *event);
void monthend_months_on_closed(monthend_months *months, const ev_head *head, const books_monthend_closed *event);
void monthend_months_on_reopened(monthend_months *months, const ev_head *head, const books_monthend_reopened *event);
void monthend_months_on_class_set(monthend_months *months, const ev_head *head, const books_monthend_class_set *event);
void monthend_months_on_rejected(monthend_months *months, const ev_head *head, const books_monthend_rejected *event);

int64_t monthend_seconds(const ev_head *head);
bool monthend_call_holds(const call_request *call);
size_t monthend_text_length(const char *text, size_t capacity);
bool monthend_all_zero(const void *bytes, size_t count);
uint8_t monthend_mark_problem(const books_monthend_marked *mark, int64_t seconds);
uint8_t monthend_close_problem(const books_monthend_closed *closing, int64_t seconds);
uint8_t monthend_reopen_problem(const books_monthend_reopened *reopen, int64_t seconds);
bool monthend_class_valid(const books_monthend_class_set *entry);
bool monthend_close_in_time(int32_t month_day, int64_t seconds);

uint32_t monthend_month_at(const monthend_months *months, int32_t month_day);
uint32_t monthend_mark_at(const monthend_months *months, const books_monthend_marked *key);
uint32_t monthend_class_at(const monthend_months *months, const char *eik);
bool monthend_class_known(const monthend_months *months, const char *eik);

void monthend_count_rejected(monthend_months *months);
void monthend_fold_mark(monthend_months *months, const books_monthend_marked *mark, int64_t seconds);
void monthend_fold_class(monthend_months *months, const books_monthend_class_set *entry);

bool monthend_answer(ev_out *out, const monthend_asked *asked, const books_answered *answered);
bool monthend_refuse(ev_out *out, const monthend_asked *asked, books_answered *answered, uint8_t reason);

#endif
