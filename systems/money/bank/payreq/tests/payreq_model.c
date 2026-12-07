#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/tests/payreq_model.h"

enum { MILLION = 1000000, IBAN_MOVED = 4, MODULUS = 97, LETTER_BASE = 10 };

static bool all_zero(const void *bytes, uint32_t count) {
    const unsigned char *byte = bytes;
    for (uint32_t index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

bool model_now_s(int64_t time_us, int64_t *now_s) {
    *now_s = time_us / MILLION;
    return time_us != INT64_MIN && time_us >= MILLION;
}

static bool call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX || call->address.system < 1 || call->address.system > CALL_SYSTEM_MAX) {
        return false;
    }
    return call->address.slot >= 1 && call->address.slot <= CALL_SLOT_MAX;
}

static bool capital(char symbol) {
    return symbol >= 'A' && symbol <= 'Z';
}

static bool digit(char symbol) {
    return symbol >= '0' && symbol <= '9';
}

static uint32_t remainder_with(uint32_t remainder, char symbol) {
    if (digit(symbol)) return (remainder * 10u + (uint32_t)(symbol - '0')) % MODULUS;
    return (remainder * 100u + (uint32_t)(symbol - 'A') + LETTER_BASE) % MODULUS;
}

bool payreq_model_iban_valid(const char *iban, uint8_t length) {
    uint32_t remainder = 0;
    if (length < BANK_IBAN_MIN || length > BANK_IBAN_MAX) return false;
    if (!capital(iban[0]) || !capital(iban[1]) || !digit(iban[2]) || !digit(iban[3])) return false;
    for (uint32_t index = 0; index < length; index++) {
        char symbol = iban[(index + IBAN_MOVED) % length];
        if (!capital(symbol) && !digit(symbol)) return false;
        remainder = remainder_with(remainder, symbol);
    }
    return remainder == 1u;
}

const money_bank_request *model_request_of(const money_bank_bank *bank, uint32_t request) {
    uint32_t used = bank->n_requests < MONEY_BANK_REQUESTS_CAP ? bank->n_requests : MONEY_BANK_REQUESTS_CAP;
    return request == 0 || request > used ? NULL : &bank->request[request - 1u];
}

static uint8_t invoice_state(const money_invoices_record *record) {
    if (record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE) return INVOICES_NOT_INVOICE;
    if (record->verdict == MONEY_INVOICES_VERDICT_INVOICE || record->corrected != 0) return INVOICES_READ;
    return record->reader_state;
}

static bool request_live(const money_bank_bank *bank, uint32_t request) {
    const money_bank_request *record = model_request_of(bank, request);
    return record != NULL && (record->status == MONEY_BANK_REQUESTED || record->status == MONEY_BANK_PAID);
}

static bool entry_live(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    if (entry == 0 || entry > ledger->n_entries || entry > LEDGER_SHARED_ENTRIES_CAP) return false;
    return (ledger->entries[entry - 1u].flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

static bool linked_elsewhere(const model_world *world, const money_invoices_record *record) {
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) return request_live(world->bank, record->paid_ref);
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) return entry_live(world->ledger, record->paid_ref);
    return record->paid_by == INVOICES_PAID_ELSEWHERE;
}

uint8_t payreq_model_link(const model_world *world, uint32_t invoice, uint32_t request) {
    uint32_t used = world->invoices->n_records < INVOICES_ID_MAX ? world->invoices->n_records : INVOICES_ID_MAX;
    const money_invoices_record *record;
    if (invoice == 0 || invoice > used) return INVOICES_REJECT_UNKNOWN;
    record = &world->invoices->records[invoice - 1u];
    if (record->paid_by == INVOICES_PAID_BY_REQUEST && record->paid_ref == request) return 0;
    if (invoice_state(record) != INVOICES_READ || record->kind == INVOICES_KIND_CREDIT_NOTE) {
        return INVOICES_REJECT_NOT_PAYABLE;
    }
    return linked_elsewhere(world, record) ? INVOICES_REJECT_ALREADY_LINKED : 0u;
}

static bool fields_bad(const model_ask *ask) {
    const bank_payreq_request *request = ask->request;
    if (request->call.ticket.person == 0 || request->reason_len < 1 || request->reason_len > BANK_REASON_MAX) return true;
    if (ask->tail_bytes != request->reason_len || request->invoice_count > BANK_INVOICES_MAX) return true;
    return !all_zero(request->reserved, sizeof request->reserved);
}

static bool iban_bad(const bank_payreq_request *request) {
    if (request->iban_len < BANK_IBAN_MIN || request->iban_len > BANK_IBAN_MAX) return true;
    if (!all_zero(request->iban + request->iban_len, BANK_IBAN_MAX - request->iban_len)) return true;
    return !payreq_model_iban_valid(request->iban, request->iban_len);
}

static bool due_bad(const model_ask *ask) {
    int64_t now_s = 0;
    if (!model_now_s(ask->time_us, &now_s)) return true;
    if (ask->request->due_day < BANK_DAY_MIN || ask->request->due_day > BANK_DAY_MAX) return true;
    return ask->request->due_day < eutime_local_day(now_s, PAYREQ_UTC_OFFSET_S);
}

static uint8_t request_problem(const model_ask *ask) {
    if (fields_bad(ask)) return BANK_PAYREQ_REJECT_BAD_FIELD;
    if (iban_bad(ask->request)) return BANK_PAYREQ_REJECT_BAD_IBAN;
    if (ask->request->amount_cents < 1 || ask->request->amount_cents > BANK_REQUEST_MAX_CENTS) {
        return BANK_PAYREQ_REJECT_BAD_AMOUNT;
    }
    return due_bad(ask) ? BANK_PAYREQ_REJECT_BAD_DATE : 0u;
}

static uint32_t pool_room(const money_bank_bank *bank) {
    uint32_t used = bank->reasons_used < MONEY_BANK_REASON_POOL_BYTES ? bank->reasons_used : MONEY_BANK_REASON_POOL_BYTES;
    return MONEY_BANK_REASON_POOL_BYTES - used;
}

static void predict_links(const model_world *world, const bank_payreq_request *request, model_answer *answer) {
    for (uint32_t index = 0; index < request->invoice_count; index++) {
        uint32_t invoice = request->invoices[index];
        answer->links[index] = payreq_model_link(world, invoice, answer->request);
        if (invoice != 0 && invoice <= INVOICES_ID_MAX) answer->sent_ids[answer->sent++] = invoice;
    }
}

model_answer payreq_model_request(const model_world *world, const model_ask *ask) {
    model_answer answer;
    memset(&answer, 0, sizeof answer);
    if (!call_holds(&ask->request->call)) return answer;
    answer.outcome = BANK_OUTCOME_REFUSED;
    answer.reason = request_problem(ask);
    if (answer.reason == 0 && world->bank->n_requests >= MONEY_BANK_REQUESTS_CAP) answer.reason = BANK_PAYREQ_REJECT_FULL;
    if (answer.reason == 0 && pool_room(world->bank) < ask->request->reason_len) answer.reason = BANK_PAYREQ_REJECT_FULL;
    if (answer.reason != 0) return answer;
    answer.outcome = BANK_OUTCOME_DONE;
    answer.request = world->bank->n_requests + 1u;
    predict_links(world, ask->request, &answer);
    return answer;
}

static uint8_t standing(const model_world *world, uint32_t request) {
    const money_bank_request *record = model_request_of(world->bank, request);
    if (record == NULL) return BANK_PAYREQ_REJECT_UNKNOWN;
    return record->status == MONEY_BANK_REQUESTED ? 0u : BANK_PAYREQ_REJECT_NOT_REQUESTED;
}

static bool paid_day_bad(const bank_payreq_mark_paid *paid, int64_t time_us) {
    int64_t now_s = 0;
    if (!model_now_s(time_us, &now_s)) return true;
    if (paid->paid_day < BANK_DAY_MIN || paid->paid_day > BANK_DAY_MAX) return true;
    return paid->paid_day > eutime_local_day(now_s, PAYREQ_UTC_OFFSET_S);
}

model_answer payreq_model_mark(const model_world *world, const bank_payreq_mark_paid *paid, int64_t time_us) {
    model_answer answer;
    memset(&answer, 0, sizeof answer);
    if (!call_holds(&paid->call)) return answer;
    answer.outcome = BANK_OUTCOME_REFUSED;
    answer.request = paid->request;
    answer.reason = paid->call.ticket.person == 0 ? BANK_PAYREQ_REJECT_BAD_FIELD : standing(world, paid->request);
    if (answer.reason == 0 && paid_day_bad(paid, time_us)) answer.reason = BANK_PAYREQ_REJECT_BAD_DATE;
    if (answer.reason == 0) answer.outcome = BANK_OUTCOME_DONE;
    return answer;
}

model_answer model_cancel(const model_world *world, const bank_payreq_cancel *cancel, int64_t time_us) {
    model_answer answer;
    int64_t now_s = 0;
    memset(&answer, 0, sizeof answer);
    if (!call_holds(&cancel->call)) return answer;
    answer.outcome = BANK_OUTCOME_REFUSED;
    answer.request = cancel->request;
    answer.reason = BANK_PAYREQ_REJECT_BAD_FIELD;
    if (cancel->call.ticket.person != 0 && cancel->reserved == 0) answer.reason = standing(world, cancel->request);
    if (answer.reason == 0 && !model_now_s(time_us, &now_s)) answer.reason = BANK_PAYREQ_REJECT_BAD_DATE;
    if (answer.reason == 0) answer.outcome = BANK_OUTCOME_DONE;
    return answer;
}
