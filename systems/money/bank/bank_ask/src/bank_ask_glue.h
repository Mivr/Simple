#ifndef SYSTEMS_MONEY_BANK_BANK_ASK_SRC_BANK_ASK_GLUE_H
#define SYSTEMS_MONEY_BANK_BANK_ASK_SRC_BANK_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/money/bank/bank_ask/bank_ask.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    BANK_ASK_CARD_BYTES = sizeof(bank_answered_card),
    BANK_ASK_REQUESTS_BYTES = sizeof(bank_answered_requests),
    BANK_ASK_REQUEST_BYTES = sizeof(bank_payreq_request)
};

typedef struct bank_ask_books {
    const money_bank_bank *bank;
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const wallet_book *wallet;
} bank_ask_books;

typedef struct bank_ask_run {
    const call_request *call;
    args_reader *reader;
    const bank_ask_books *books;
    ev_out *out;
    int32_t today;
    int32_t tonight;
} bank_ask_run;

typedef struct bank_ask_asking {
    bank_payreq_request request;
    core_str_t reason;
    const wallet_payee *payee;
} bank_ask_asking;

unsigned char *bank_ask_emit_bank_answered_card(ev_out *out, const bank_answered_card *event, uint32_t tail_bytes);
unsigned char *bank_ask_emit_bank_answered_requests(ev_out *out, const bank_answered_requests *event,
                                                    uint32_t tail_bytes);
unsigned char *bank_ask_emit_bank_payreq_request(ev_out *out, const bank_payreq_request *event, uint32_t tail_bytes);
bool bank_ask_emit_bank_payreq_mark_paid(ev_out *out, const bank_payreq_mark_paid *event);
bool bank_ask_emit_bank_payreq_cancel(ev_out *out, const bank_payreq_cancel *event);
const money_bank_bank *bank_ask_read_bank(const ev_view *view);
const money_invoices_slice *bank_ask_read_invoices(const ev_view *view);
const money_ledger_shared_ledger *bank_ask_read_ledger(const ev_view *view);
const wallet_book *bank_ask_read_wallet(const ev_view *view);

void bank_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void bank_ask_card_income(const bank_ask_run *run);
void bank_ask_wallet(const bank_ask_run *run);
void bank_ask_request_payment(const bank_ask_run *run);
void bank_ask_list_requests(const bank_ask_run *run);
void bank_ask_mark_paid(const bank_ask_run *run);
void bank_ask_cancel_request(const bank_ask_run *run);

void bank_ask_answer_card(const bank_ask_run *run, bank_answered_card *answered);
void bank_ask_answer_requests(const bank_ask_run *run, bank_answered_requests *answered, core_str_t text);
bool bank_ask_refused(const bank_ask_run *run);
void bank_ask_known(const bank_ask_run *run, const char *const *names, uint8_t count);

void bank_ask_put_day(core_buf_t *text, int64_t day);
void bank_ask_fail_number(args_reader *reader, const char *before, uint64_t number, const char *after);
uint32_t bank_ask_request_id(const bank_ask_run *run, const args_field *field);
int32_t bank_ask_day_or_zero(int32_t day);
void bank_ask_send_request(const bank_ask_run *run, bank_ask_asking *asking);

#endif
