#ifndef SYSTEMS_MONEY_BOOKS_FISCAL_SRC_FISCAL_GLUE_H
#define SYSTEMS_MONEY_BOOKS_FISCAL_SRC_FISCAL_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/books/fiscal/fiscal.h"

enum {
    FISCAL_VALID = 0,
    FISCAL_KINDS = 2,
    FISCAL_SOURCES = 2,
    FISCAL_ANSWERED_BYTES = 120,
    FISCAL_FLAGS_ALL = BOOKS_REPORT_CHECKED | BOOKS_REPORT_OTHER_GROUPS
};

_Static_assert(sizeof(books_answered) == FISCAL_ANSWERED_BYTES, "books.answered_devices is 120 bytes");

typedef struct fiscal_held {
    const books_fiscal_report_set *report[FISCAL_KINDS][FISCAL_SOURCES];
} fiscal_held;

typedef struct fiscal_asked {
    const call_request *call;
    int32_t month_day;
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    uint8_t added;
} fiscal_asked;

const fiscal_book *fiscal_read_book(const ev_view *view);

bool fiscal_emit_device_set(ev_out *out, const books_fiscal_device_set *event);
bool fiscal_emit_report_set(ev_out *out, const books_fiscal_report_set *event);
bool fiscal_emit_rejected(ev_out *out, const books_fiscal_rejected *event);
unsigned char *fiscal_emit_answered(ev_out *out, const books_answered *event, uint32_t tail_bytes);

void fiscal_on_set_device(const ev_view *view, const ev_head *head, const books_monthend_set_device *event,
                          ev_out *out);
void fiscal_on_submit_report(const ev_view *view, const ev_head *head,
                             const books_monthend_submit_fiscal_report *event, ev_out *out);

void fiscal_book_on_device_set(fiscal_book *book, const ev_head *head, const books_fiscal_device_set *event);
void fiscal_book_on_report_set(fiscal_book *book, const ev_head *head, const books_fiscal_report_set *event);
void fiscal_book_on_rejected(fiscal_book *book, const ev_head *head, const books_fiscal_rejected *event);
void fiscal_book_on_closed(fiscal_book *book, const ev_head *head, const books_monthend_closed *event);
void fiscal_book_on_reopened(fiscal_book *book, const ev_head *head, const books_monthend_reopened *event);

bool fiscal_all_zero(const void *bytes, size_t count);
bool fiscal_month_ok(int32_t month_day);
int64_t fiscal_magnitude(int64_t cents);
int64_t fiscal_sum(int64_t left, int64_t right);
int64_t fiscal_difference(int64_t left, int64_t right);
uint8_t fiscal_held_bit(uint8_t kind, uint8_t source);
int64_t fiscal_group_vat(int64_t turnover, uint16_t rate);

uint8_t fiscal_device_problem(const books_fiscal_device_set *device);
uint8_t fiscal_report_field_problem(const books_fiscal_report_set *report);
uint8_t fiscal_report_range_problem(const books_fiscal_report_set *report);

uint32_t fiscal_devices_used(const fiscal_book *book);
uint32_t fiscal_reports_used(const fiscal_book *book);
uint32_t fiscal_report_at(const fiscal_book *book, const books_fiscal_report_set *key);
bool fiscal_same_key(const books_fiscal_report_set *left, const books_fiscal_report_set *right);
const books_fiscal_report_set *fiscal_report_any(const fiscal_book *book, const fiscal_key *key);
void fiscal_hold(const fiscal_book *book, uint8_t device, int32_t month_day, fiscal_held *held);
int32_t fiscal_month_index(int32_t month_day);
bool fiscal_register_ok(uint8_t register_kind);
bool fiscal_receipts_of(const money_sales_shared_sales *sales, const fiscal_month *month, fiscal_expected *expected);

bool fiscal_call_holds(const call_request *call);
void fiscal_count_rejected(fiscal_book *book);
bool fiscal_answer(ev_out *out, const fiscal_asked *asked, uint8_t outcome, uint8_t reason);
bool fiscal_refuse(ev_out *out, const fiscal_asked *asked, uint16_t request, uint8_t reason);

#endif
