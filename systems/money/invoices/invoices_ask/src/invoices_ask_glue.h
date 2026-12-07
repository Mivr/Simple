#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_ASK_SRC_INVOICES_ASK_GLUE_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_ASK_SRC_INVOICES_ASK_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/money/invoices/invoices_ask/invoices_ask.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    INVOICES_ASK_FIXED_SUBMIT_FILE = 72,
    INVOICES_ASK_FIXED_SUBMIT_READING = 160,
    INVOICES_ASK_FIXED_CORRECT = 136,
    INVOICES_ASK_FIXED_LINK_PAYMENT = 48,
    INVOICES_ASK_FIXED_MARK_NOT_INVOICE = 40,
    INVOICES_ASK_FIXED_ANSWERED_FILES = 56,
    INVOICES_ASK_FIXED_ANSWERED_LIST = 88,
    INVOICES_ASK_WORDS = 6,
    INVOICES_ASK_DAYS = 3,
    INVOICES_ASK_AMOUNTS = 3
};

_Static_assert(sizeof(invoices_submit_file) == INVOICES_ASK_FIXED_SUBMIT_FILE, "the fixed part of submit_file");
_Static_assert(sizeof(invoices_submit_reading) == INVOICES_ASK_FIXED_SUBMIT_READING, "the fixed part of submit_reading");
_Static_assert(sizeof(invoices_correct) == INVOICES_ASK_FIXED_CORRECT, "the fixed part of correct");
_Static_assert(sizeof(invoices_link_payment) == INVOICES_ASK_FIXED_LINK_PAYMENT, "the fixed part of link_payment");
_Static_assert(sizeof(invoices_mark_not_invoice) == INVOICES_ASK_FIXED_MARK_NOT_INVOICE, "the fixed part of the mark");
_Static_assert(sizeof(invoices_answered_files) == INVOICES_ASK_FIXED_ANSWERED_FILES, "the fixed part of answered_files");
_Static_assert(sizeof(invoices_answered_list) == INVOICES_ASK_FIXED_ANSWERED_LIST, "the fixed part of answered_list");

typedef struct invoices_ask_run {
    const call_request *call;
    args_reader *reader;
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    ev_out *out;
} invoices_ask_run;

typedef struct invoices_ask_values {
    core_str_t words[INVOICES_ASK_WORDS];
    int32_t days[INVOICES_ASK_DAYS];
    int32_t cents[INVOICES_ASK_AMOUNTS];
    uint16_t given;
    uint16_t review;
    uint16_t currency;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint8_t clearing;
    uint8_t reserved[2];
    uint8_t confidence[INVOICES_FIELDS];
} invoices_ask_values;

extern const char *const invoices_ask_field_names[INVOICES_FIELDS];

unsigned char *invoices_ask_emit_invoices_submit_file(ev_out *out, const invoices_submit_file *event, uint32_t tail_bytes);
unsigned char *invoices_ask_emit_invoices_submit_reading(ev_out *out, const invoices_submit_reading *event,
                                                         uint32_t tail_bytes);
unsigned char *invoices_ask_emit_invoices_correct(ev_out *out, const invoices_correct *event, uint32_t tail_bytes);
unsigned char *invoices_ask_emit_invoices_link_payment(ev_out *out, const invoices_link_payment *event,
                                                       uint32_t tail_bytes);
bool invoices_ask_emit_invoices_unlink_payment(ev_out *out, const invoices_unlink_payment *event);
unsigned char *invoices_ask_emit_invoices_mark_not_invoice(ev_out *out, const invoices_mark_not_invoice *event,
                                                           uint32_t tail_bytes);
unsigned char *invoices_ask_emit_invoices_answered_files(ev_out *out, const invoices_answered_files *event,
                                                         uint32_t tail_bytes);
unsigned char *invoices_ask_emit_invoices_answered_list(ev_out *out, const invoices_answered_list *event,
                                                        uint32_t tail_bytes);
const money_invoices_slice *invoices_ask_read_invoices(const ev_view *view);
const money_ledger_shared_ledger *invoices_ask_read_ledger(const ev_view *view);

void invoices_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void invoices_ask_submit_file(const invoices_ask_run *run);
void invoices_ask_list_files(const invoices_ask_run *run);
void invoices_ask_submit_reading(const invoices_ask_run *run);
void invoices_ask_list(const invoices_ask_run *run);
void invoices_ask_get(const invoices_ask_run *run);
void invoices_ask_correct(const invoices_ask_run *run);
void invoices_ask_link(const invoices_ask_run *run);
void invoices_ask_unlink(const invoices_ask_run *run);
void invoices_ask_mark(const invoices_ask_run *run);

bool invoices_ask_settled(const invoices_ask_run *run);
void invoices_ask_answer_files(const invoices_ask_run *run, invoices_answered_files *answered);
void invoices_ask_answer_list(const invoices_ask_run *run, invoices_answered_list *answered, core_str_t supplier);
void invoices_ask_commit(ev_out *out, unsigned char *tail, const core_str_t *parts, uint8_t count);

bool invoices_ask_keys(const invoices_ask_run *run, const char *const *names, uint8_t count);
bool invoices_ask_bound(const invoices_ask_run *run);
args_rc invoices_ask_invoice(const invoices_ask_run *run, const char *missing, uint32_t *invoice);
void invoices_ask_offset(const invoices_ask_run *run, uint32_t *offset);
void invoices_ask_fail_number(const invoices_ask_run *run, const char *before, uint64_t number, const char *after);
bool invoices_ask_checksum(core_str_t digits, uint8_t checksum[INVOICES_CHECKSUM_BYTES]);
uint8_t invoices_ask_mime(core_str_t mime_type);

void invoices_ask_values_read(const invoices_ask_run *run, bool read_outcome, invoices_ask_values *values);
uint16_t invoices_ask_currency_of(core_str_t code);
void invoices_ask_copy_code(char *target, uint8_t *length, core_str_t code, size_t capacity);

#endif
