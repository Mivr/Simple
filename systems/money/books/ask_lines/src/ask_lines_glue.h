#ifndef SYSTEMS_MONEY_BOOKS_ASK_LINES_SRC_ASK_LINES_GLUE_H
#define SYSTEMS_MONEY_BOOKS_ASK_LINES_SRC_ASK_LINES_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/money/books/ask_lines/ask_lines.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/shared/money_invoices/money_invoices.h"

enum {
    ASK_LINES_ANSWERED_BYTES = sizeof(books_answered),
    ASK_LINES_BATCH_BYTES = sizeof(books_submit_lines),
    ASK_LINES_FIELD_TEXT_BYTES = 200,
    ASK_LINES_MISSING_TEXT_BYTES = 48
};

typedef struct ask_lines_books {
    const bankbook_book *book;
    const money_invoices_slice *invoices;
} ask_lines_books;

typedef struct ask_lines_run {
    const call_request *call;
    args_reader *reader;
    const ask_lines_books *books;
    ask_lines_scratch *scratch;
    ev_out *out;
    int32_t today;
} ask_lines_run;

typedef struct ask_lines_naming {
    char missing[ASK_LINES_MISSING_TEXT_BYTES];
    char wrong[ASK_LINES_FIELD_TEXT_BYTES];
    args_field field;
} ask_lines_naming;

typedef struct ask_lines_range {
    int32_t month;
    int32_t from_day;
    int32_t to_day;
    uint32_t offset;
    uint8_t account;
    uint8_t source;
    uint8_t status;
    uint8_t month_given;
} ask_lines_range;

bool ask_lines_emit_books_set_account(ev_out *out, const books_set_account *event);
bool ask_lines_emit_books_submit_statement(ev_out *out, const books_submit_statement *event);
unsigned char *ask_lines_emit_books_submit_lines(ev_out *out, const books_submit_lines *event, uint32_t tail_bytes);
unsigned char *ask_lines_emit_books_answered_lines(ev_out *out, const books_answered *event, uint32_t tail_bytes);
const bankbook_book *ask_lines_read_book(const ev_view *view);
const money_invoices_slice *ask_lines_read_invoices(const ev_view *view);

void ask_lines_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void ask_lines_accounts(const ask_lines_run *run);
void ask_lines_set_account(const ask_lines_run *run);
void ask_lines_submit_statement(const ask_lines_run *run);
void ask_lines_submit_lines(const ask_lines_run *run);
void ask_lines_lines(const ask_lines_run *run);

void ask_lines_answer(const ask_lines_run *run, books_answered *answered, core_str_t text);
bool ask_lines_refused(const ask_lines_run *run);
void ask_lines_known(const ask_lines_run *run, const char *const *names, uint8_t count);
const args_keys *ask_lines_keys_of(const char *const *names, uint8_t count, args_keys *keys);

void ask_lines_name(ask_lines_naming *naming, const char *prefix, const char *name, const char *rest);
void ask_lines_need(ask_lines_naming *naming, const char *prefix, const char *name);
void ask_lines_fail_number(args_reader *reader, const char *before, uint64_t number, const char *after);
void ask_lines_put_label(core_buf_t *text, const bankbook_book *book, uint32_t account);
args_rc ask_lines_account(const ask_lines_run *run, uint8_t *account);
args_rc ask_lines_statement(const ask_lines_run *run, uint16_t *statement);
args_rc ask_lines_file(const ask_lines_run *run, const char *name, uint32_t *file);
args_rc ask_lines_day(args_reader *reader, const char *prefix, const char *name, int32_t *day);
args_rc ask_lines_balance(args_reader *reader, const char *prefix, const char *name, int64_t *cents);
args_rc ask_lines_month(args_reader *reader, int32_t *month);
int32_t ask_lines_this_month(int32_t today);
int32_t ask_lines_last_month(int32_t today);

void ask_lines_read_range(const ask_lines_run *run, ask_lines_range *range);
void ask_lines_read_line(args_reader *reader, const json_value_t *record, uint32_t index, books_line_put *line);
void ask_lines_ref_of(core_str_t text, uint8_t ref[BOOKS_REF_BYTES]);

#endif
