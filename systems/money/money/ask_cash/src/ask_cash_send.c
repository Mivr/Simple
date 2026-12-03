#include <stdint.h>
#include <string.h>

#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static void ask_cash_copy(unsigned char *tail, core_str_t text) {
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
}

void ask_cash_send_add(const ask_cash_run *run, const ask_cash_draft *draft) {
    money_ledger_add request = draft->request;
    uint32_t first = (uint32_t)draft->counterparty.len;
    uint32_t second = (uint32_t)draft->note.len;
    unsigned char *tail = NULL;
    request.call = *run->call;
    request.counterparty_bytes = (uint16_t)first;
    request.note_bytes = (uint16_t)second;
    request.flags = draft->before_count ? LEDGER_SHARED_FLAG_BEFORE_COUNT : 0u;
    tail = ask_cash_emit_money_ledger_add(run->out, &request, first + second);
    if (tail == NULL) return;
    ask_cash_copy(tail, draft->counterparty);
    ask_cash_copy(tail + first, draft->note);
    ev_commit(run->out);
}

void ask_cash_send_void(const ask_cash_run *run, const money_ledger_void *request, core_str_t reason) {
    money_ledger_void fixed = *request;
    unsigned char *tail = NULL;
    fixed.call = *run->call;
    fixed.reason_bytes = (uint8_t)reason.len;
    tail = ask_cash_emit_money_ledger_void(run->out, &fixed, (uint32_t)reason.len);
    if (tail == NULL) return;
    ask_cash_copy(tail, reason);
    ev_commit(run->out);
}

void ask_cash_send_count(const ask_cash_run *run, const money_ledger_count *request, core_str_t note) {
    money_ledger_count fixed = *request;
    unsigned char *tail = NULL;
    fixed.call = *run->call;
    fixed.note_bytes = (uint16_t)note.len;
    tail = ask_cash_emit_money_ledger_count(run->out, &fixed, (uint32_t)note.len);
    if (tail == NULL) return;
    ask_cash_copy(tail, note);
    ev_commit(run->out);
}
