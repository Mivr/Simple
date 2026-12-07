#ifndef SYSTEMS_MONEY_MONEY_ASK_CASH_SRC_ASK_CASH_GLUE_H
#define SYSTEMS_MONEY_MONEY_ASK_CASH_SRC_ASK_CASH_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/money/money/ask_cash/ask_cash.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { ASK_CASH_LATE_BYTES = 128, ASK_CASH_LINE_BYTES = 256 };

typedef struct ask_cash_run {
    const call_request *call;
    args_reader *reader;
    core_buf_t *text;
    const money_ledger_shared_ledger *ledger;
    const money_sales_shared_sales *sales;
    ev_out *out;
    int64_t now_utc;
    int32_t tonight;
    char late[ASK_CASH_LATE_BYTES];
} ask_cash_run;

typedef struct ask_cash_draft {
    money_ledger_add request;
    core_str_t counterparty;
    core_str_t note;
    bool has_night;
    bool has_kind;
    bool has_category;
    bool before_count;
} ask_cash_draft;

unsigned char *ask_cash_emit_money_ledger_add(ev_out *out, const money_ledger_add *event, uint32_t tail_bytes);
unsigned char *ask_cash_emit_money_ledger_void(ev_out *out, const money_ledger_void *event, uint32_t tail_bytes);
unsigned char *ask_cash_emit_money_ledger_count(ev_out *out, const money_ledger_count *event, uint32_t tail_bytes);
unsigned char *ask_cash_emit_money_answered_cash_books(ev_out *out, const money_answered_cash_books *event,
                                                       uint32_t tail_bytes);
unsigned char *ask_cash_emit_money_answered_cash_write(ev_out *out, const money_answered_cash_write *event,
                                                       uint32_t tail_bytes);
const money_ledger_shared_ledger *ask_cash_read_ledger_shared(const ev_view *view);
const money_sales_shared_sales *ask_cash_read_sales_shared(const ev_view *view);

void ask_cash_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void ask_cash_list(ask_cash_run *run);
void ask_cash_balance(ask_cash_run *run);
void ask_cash_summary(ask_cash_run *run);
void ask_cash_counts(ask_cash_run *run);
void ask_cash_add(ask_cash_run *run);
void ask_cash_void(ask_cash_run *run);
void ask_cash_count(ask_cash_run *run);
void ask_cash_till(ask_cash_run *run);

void ask_cash_refuse(const ask_cash_run *run);
void ask_cash_read(const ask_cash_run *run, money_answered_cash_books *answered);
void ask_cash_not_booked(const ask_cash_run *run, money_answered_cash_write *answered);
void ask_cash_send_add(const ask_cash_run *run, const ask_cash_draft *draft);
void ask_cash_send_void(const ask_cash_run *run, const money_ledger_void *request, core_str_t reason);
void ask_cash_send_count(const ask_cash_run *run, const money_ledger_count *request, core_str_t note);

bool ask_cash_keys(const ask_cash_run *run, const char *const *names, uint8_t count);
void ask_cash_offset(const ask_cash_run *run, const args_field *field, uint32_t *offset);
void ask_cash_range(const ask_cash_run *run, int32_t span, money_answered_cash_books *answered);
void ask_cash_range_required(const ask_cash_run *run, money_answered_cash_books *answered);
args_rc ask_cash_entry_id(const ask_cash_run *run, const args_field *field, uint32_t *entry);
args_rc ask_cash_write_date(const ask_cash_run *run, const char *missing, int32_t *night);
bool ask_cash_write_night_ok(const ask_cash_run *run, int32_t night);
void ask_cash_flag(const ask_cash_run *run, const args_field *field, bool *value);
args_rc ask_cash_direction(const ask_cash_run *run, uint8_t *direction);
args_rc ask_cash_kind(const ask_cash_run *run, uint8_t *kind);
args_rc ask_cash_category(const ask_cash_run *run, uint8_t *category);
args_rc ask_cash_till_word(const ask_cash_run *run, uint8_t *till);

void ask_cash_combination(const ask_cash_run *run, ask_cash_draft *draft);

int32_t ask_cash_listing_night(int32_t night);
void ask_cash_fail_line(const ask_cash_run *run, core_buf_t *line);
void ask_cash_put(core_buf_t *text, const char *literal);
void ask_cash_put_date(core_buf_t *text, int32_t night);
void ask_cash_put_cents(core_buf_t *text, int64_t cents);
void ask_cash_put_local_time(core_buf_t *text, int64_t utc);
void ask_cash_put_late(ask_cash_run *run);

#endif
