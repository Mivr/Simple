#ifndef SYSTEMS_MONEY_BOOKS_ASK_CLOSE_SRC_ASK_CLOSE_GLUE_H
#define SYSTEMS_MONEY_BOOKS_ASK_CLOSE_SRC_ASK_CLOSE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/money/books/ask_close/ask_close.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/shared/money_invoices/money_invoices.h"

enum { ASK_CLOSE_ANSWERED_BYTES = sizeof(books_answered) };

typedef struct ask_close_inputs {
    const monthend_months *months;
    const bankbook_book *book;
    const fiscal_book *fiscal;
    const money_invoices_slice *invoices;
} ask_close_inputs;

typedef struct ask_close_run {
    const call_request *call;
    args_reader *reader;
    const ask_close_inputs *reads;
    ev_out *out;
} ask_close_run;

typedef struct ask_close_month {
    int32_t month_day;
    uint8_t given;
    uint8_t reserved[3];
} ask_close_month;

typedef struct ask_close_device_wanted {
    books_monthend_set_device request;
    uint8_t serial_given;
    uint8_t memory_given;
    uint8_t reserved[6];
} ask_close_device_wanted;

bool ask_close_emit_books_monthend_confirm(ev_out *out, const books_monthend_confirm *event);
bool ask_close_emit_books_monthend_set_device(ev_out *out, const books_monthend_set_device *event);
bool ask_close_emit_books_monthend_submit_fiscal_report(ev_out *out, const books_monthend_submit_fiscal_report *event);
bool ask_close_emit_books_monthend_set_supplier_class(ev_out *out, const books_monthend_set_supplier_class *event);
bool ask_close_emit_books_monthend_close(ev_out *out, const books_monthend_close *event);
bool ask_close_emit_books_monthend_reopen(ev_out *out, const books_monthend_reopen *event);
unsigned char *ask_close_emit_books_answered_status(ev_out *out, const books_answered *event, uint32_t tail_bytes);
unsigned char *ask_close_emit_books_answered_pnl(ev_out *out, const books_answered *event, uint32_t tail_bytes);
unsigned char *ask_close_emit_books_answered_devices(ev_out *out, const books_answered *event, uint32_t tail_bytes);
unsigned char *ask_close_emit_books_answered_export(ev_out *out, const books_answered *event, uint32_t tail_bytes);
const monthend_months *ask_close_read_months(const ev_view *view);
const bankbook_book *ask_close_read_book(const ev_view *view);
const fiscal_book *ask_close_read_fiscal(const ev_view *view);
const money_invoices_slice *ask_close_read_invoices(const ev_view *view);

void ask_close_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void ask_close_status(const ask_close_run *run);
void ask_close_confirm(const ask_close_run *run);
void ask_close_devices(const ask_close_run *run);
void ask_close_set_device(const ask_close_run *run);
void ask_close_report(const ask_close_run *run);
void ask_close_fiscal(const ask_close_run *run);
void ask_close_class(const ask_close_run *run);
void ask_close_pnl(const ask_close_run *run);
void ask_close_export(const ask_close_run *run);
void ask_close_close(const ask_close_run *run);
void ask_close_reopen(const ask_close_run *run);

void ask_close_answer(const ask_close_run *run, books_answered *answered, core_str_t text);
bool ask_close_settled(const ask_close_run *run);
bool ask_close_keys(const ask_close_run *run, const char *const *names, uint8_t count);
void ask_close_fail_number(const ask_close_run *run, const char *before, uint64_t number, const char *after);
void ask_close_month_of(const ask_close_run *run, bool required, ask_close_month *month);
args_rc ask_close_device(const ask_close_run *run, const char *missing, uint8_t *device);
uint8_t ask_close_chosen(const ask_close_run *run, const args_field *field, const args_keys *words, uint8_t absent);
uint8_t ask_close_held_length(uint8_t length, uint8_t most);

void ask_close_read_device(const ask_close_run *run, ask_close_device_wanted *wanted);
bool ask_close_device_complete(const ask_close_run *run, const ask_close_device_wanted *wanted);
bool ask_close_device_free(const ask_close_run *run, const ask_close_device_wanted *wanted);
void ask_close_read_figures(const ask_close_run *run, books_monthend_submit_fiscal_report *request);
void ask_close_read_counters(const ask_close_run *run, books_monthend_submit_fiscal_report *request);

#endif
