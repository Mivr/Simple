#include <string.h>

#include "systems/money/bank/bank_ask/tests/bank_ask_model.h"

enum { HEX_PAIRS = 16, IBAN_SHORTEST = 15, IBAN_LONGEST = 34, IBAN_HEAD = 4 };

typedef struct model_asking {
    bank_payreq_request request;
    const char *reason;
    const wallet_payee *payee;
    model_text text;
} model_asking;

typedef struct model_refusal {
    bank_answered_requests answered;
    model_text named;
} model_refusal;

static model_asking asked;
static model_refusal refused;

static const char payee_text[] = "beneficiary_id: give a beneficiary_id from get_wallet.";

static uint8_t hex_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return (uint8_t)(symbol - '0');
    return (uint8_t)(symbol - 'a' + 10);
}

static const wallet_payee *payee_of(const wallet_book *book, const char *hex) {
    uint8_t account[HEX_PAIRS];
    uint32_t used = book->n_payees < WALLET_PAYEES_CAP ? book->n_payees : WALLET_PAYEES_CAP;
    for (size_t index = 0; index < HEX_PAIRS; index++) {
        account[index] = (uint8_t)(hex_value(hex[index * 2u]) * 16u + hex_value(hex[index * 2u + 1u]));
    }
    for (uint32_t index = 0; index < used; index++) {
        if (memcmp(book->payees[index].account, account, sizeof account) == 0) return &book->payees[index];
    }
    return NULL;
}

static void keep_iban(bank_payreq_request *request, const char *iban, size_t length) {
    size_t kept = length < BANK_IBAN_MAX ? length : BANK_IBAN_MAX;
    memset(request->iban, 0, sizeof request->iban);
    memcpy(request->iban, iban, kept);
    request->iban_len = (uint8_t)kept;
}

static void beneficiary(const model_call *call, const model_world *world, model_asking *asking) {
    bool by_id = call->payee->shape != MODEL_ABSENT;
    bool by_iban = call->iban->shape != MODEL_ABSENT;
    if (by_id == by_iban) {
        bank_ask_model_fail(&asking->text, "give either beneficiary_id or iban.");
    } else if (by_iban && call->iban->shape == MODEL_WRONG) {
        bank_ask_model_fail(&asking->text, "iban: give 15 to 34 letters and digits starting with a country code and two "
                                  "digits; spaces are removed.");
    } else if (by_iban) {
        keep_iban(&asking->request, call->iban->text, strlen(call->iban->text));
    } else if (call->payee->shape == MODEL_GOOD) {
        asking->payee = payee_of(world->wallet, call->payee->text);
    }
    if (by_id && !by_iban && asking->payee == NULL) bank_ask_model_fail(&asking->text, payee_text);
    if (asking->payee != NULL) keep_iban(&asking->request, asking->payee->iban, asking->payee->iban_len);
}

static void amount_reason(const model_call *call, model_asking *asking) {
    if (call->amount->shape == MODEL_ABSENT) bank_ask_model_fail(&asking->text, "amount: required.");
    if (call->amount->shape == MODEL_WRONG) {
        bank_ask_model_fail(&asking->text, "amount: give euro from 0.01 to 100000 with at most two decimals.");
    }
    if (call->reason->shape == MODEL_ABSENT) bank_ask_model_fail(&asking->text, "reason: required.");
    if (call->reason->shape == MODEL_WRONG) {
        bank_ask_model_fail(&asking->text, "reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 "
                                  "Latin letters).");
    }
    asking->request.amount_cents = (int32_t)call->amount->number;
    asking->reason = call->reason->text;
}

static void due(const model_call *call, const model_world *world, model_asking *asking) {
    const model_pick *date = &call->dates[MODEL_DUE];
    int64_t last = (int64_t)world->today + 366;
    if (date->shape == MODEL_ABSENT) bank_ask_model_fail(&asking->text, "due_date: required.");
    if (date->shape == MODEL_WRONG) {
        bank_ask_model_fail(&asking->text, "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    }
    if (date->shape != MODEL_GOOD) return;
    asking->request.due_day = (int32_t)date->number;
    if (date->number < world->today || date->number > last) {
        model_fail_day(&asking->text, "due_date: give a date from today to ", last, ".");
    }
}

static uint32_t invoices_used(const money_invoices_slice *slice) {
    return slice->n_records < MONEY_INVOICES_CAP ? slice->n_records : MONEY_INVOICES_CAP;
}

static void invoices(const model_call *call, const model_world *world, model_asking *asking) {
    const model_ids *ids = &call->invoices;
    if (ids->shape == MODEL_WRONG) bank_ask_model_fail(&asking->text, "invoice_ids: give 1 to 16 different invoice ids.");
    if (ids->shape != MODEL_GOOD || asking->text.failed) return;
    for (uint8_t index = 0; index < ids->count; index++) {
        if (ids->ids[index] > invoices_used(world->invoices)) {
            model_fail_number(&asking->text, "invoice_ids: no invoice ", ids->ids[index], ".");
            return;
        }
        asking->request.invoices[index] = ids->ids[index];
        asking->request.invoice_count = (uint8_t)(index + 1u);
    }
}

static const money_invoices_record *read_record(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = NULL;
    if (invoice == 0u || invoice > invoices_used(slice)) return NULL;
    record = &slice->records[invoice - 1u];
    if (record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE) return NULL;
    if (record->verdict == MONEY_INVOICES_VERDICT_INVOICE || record->corrected != 0) return record;
    return record->reader_state == INVOICES_READ ? record : NULL;
}

static uint8_t request_status(const money_bank_bank *bank, uint32_t request) {
    uint32_t used = bank->n_requests < MONEY_BANK_REQUESTS_CAP ? bank->n_requests : MONEY_BANK_REQUESTS_CAP;
    if (request == 0u || request > used) return 0;
    return bank->request[request - 1u].status;
}

static bool entry_live(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    if (entry == 0u || entry > ledger->n_entries || entry > LEDGER_SHARED_ENTRIES_CAP) return false;
    return (ledger->entries[entry - 1u].flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

static uint8_t linked(const model_world *world, const money_invoices_record *record, uint32_t *other) {
    uint8_t status = request_status(world->bank, record->paid_ref);
    if (record->paid_by == INVOICES_PAID_BY_REQUEST && status == MONEY_BANK_REQUESTED) {
        *other = record->paid_ref;
        return BANK_REFUSAL_INVOICE_IN_REQUEST;
    }
    if (record->paid_by == INVOICES_PAID_BY_REQUEST && status == MONEY_BANK_PAID) return BANK_REFUSAL_INVOICE_PAID;
    if (record->paid_by == INVOICES_PAID_BY_LEDGER && entry_live(world->ledger, record->paid_ref)) {
        return BANK_REFUSAL_INVOICE_PAID;
    }
    if (record->paid_by == INVOICES_PAID_ELSEWHERE) return BANK_REFUSAL_INVOICE_PAID;
    return (record->flags & INVOICES_FLAG_PRINTED_PAID) != 0 ? BANK_REFUSAL_INVOICE_PAID : BANK_REFUSAL_NONE;
}

static uint8_t payable(const model_world *world, uint32_t invoice, uint32_t *other) {
    const money_invoices_record *record = read_record(world->invoices, invoice);
    if (record == NULL || record->kind == INVOICES_KIND_CREDIT_NOTE) return BANK_REFUSAL_INVOICE_NOT_PAYABLE;
    return linked(world, record, other);
}

static bool iban_symbol_holds(char symbol, size_t index) {
    bool capital = symbol >= 'A' && symbol <= 'Z';
    bool digit = symbol >= '0' && symbol <= '9';
    if (index < 2u) return capital;
    if (index < IBAN_HEAD) return digit;
    return capital || digit;
}

static bool iban_shaped(const char *iban, size_t length) {
    if (length < IBAN_SHORTEST || length > IBAN_LONGEST) return false;
    for (size_t index = 0; index < length; index++) {
        if (!iban_symbol_holds(iban[index], index)) return false;
    }
    return true;
}

static bool iban_valid(const char *iban, size_t length) {
    uint32_t remainder = 0;
    if (!iban_shaped(iban, length)) return false;
    for (size_t index = 0; index < length; index++) {
        char symbol = iban[(index + IBAN_HEAD) % length];
        if (symbol >= '0' && symbol <= '9') remainder = (remainder * 10u + (uint32_t)(symbol - '0')) % 97u;
        else remainder = (remainder * 100u + (uint32_t)(symbol - 'A') + 10u) % 97u;
    }
    return remainder == 1u;
}

static size_t invoice_iban(const money_invoices_slice *slice, uint32_t invoice, const char **iban) {
    const money_invoices_record *record = read_record(slice, invoice);
    const money_invoices_iban *entry = NULL;
    size_t length = 0;
    if (record == NULL || record->iban == 0u || record->iban > slice->n_ibans) return 0;
    if (record->iban > MONEY_INVOICES_IBANS_CAP) return 0;
    entry = &slice->ibans[record->iban - 1u];
    length = entry->length <= sizeof entry->iban ? entry->length : sizeof entry->iban;
    *iban = entry->iban;
    return iban_valid(entry->iban, length) ? length : 0;
}

static uint8_t iban_named(const model_world *world, uint32_t invoice, const bank_payreq_request *request,
                          model_text *named) {
    const char *iban = NULL;
    size_t length = invoice_iban(world->invoices, invoice, &iban);
    if (length == 0u) return BANK_REFUSAL_INVOICE_NO_IBAN;
    if (length == request->iban_len && memcmp(iban, request->iban, length) == 0) return BANK_REFUSAL_NONE;
    memcpy(named->text, iban, length);
    named->length = length;
    return BANK_REFUSAL_INVOICE_OTHER_IBAN;
}

static bool invoices_payable(const model_world *world, const bank_payreq_request *request, model_refusal *refusal) {
    for (uint8_t index = 0; index < request->invoice_count; index++) {
        refusal->answered.invoice = request->invoices[index];
        refusal->answered.refusal = payable(world, request->invoices[index], &refusal->answered.other_request);
        if (refusal->answered.refusal != BANK_REFUSAL_NONE) return false;
    }
    for (uint8_t index = 0; index < request->invoice_count; index++) {
        refusal->answered.invoice = request->invoices[index];
        refusal->answered.refusal = iban_named(world, request->invoices[index], request, &refusal->named);
        if (refusal->answered.refusal != BANK_REFUSAL_NONE) return false;
    }
    refusal->answered.invoice = 0;
    return true;
}

static bool allowed(const model_world *world, const model_asking *asking, model_refusal *refusal) {
    if (asking->payee != NULL && (asking->payee->flags & BANK_BENEFICIARY_GONE) != 0) {
        memcpy(refusal->answered.account, asking->payee->account, BANK_ID_BYTES);
        refusal->answered.refusal = BANK_REFUSAL_BENEFICIARY_GONE;
        return false;
    }
    if (!invoices_payable(world, &asking->request, refusal)) return false;
    if (world->bank->n_requests >= MONEY_BANK_REQUESTS_CAP) {
        refusal->answered.refusal = BANK_REFUSAL_LIST_FULL;
        return false;
    }
    if (asking->request.iban_len >= IBAN_SHORTEST) return true;
    refusal->answered.refusal = BANK_REFUSAL_NOT_VALID;
    refusal->answered.module_reason = BANK_PAYREQ_REJECT_BAD_IBAN;
    return false;
}

void model_request_payment(const model_call *call, const call_request *prefix, const model_world *world,
                           model_expect *want) {
    memset(&asked, 0, sizeof asked);
    memset(&refused, 0, sizeof refused);
    asked.request.call = *prefix;
    model_unknown(&asked.text, call);
    beneficiary(call, world, &asked);
    amount_reason(call, &asked);
    due(call, world, &asked);
    invoices(call, world, &asked);
    if (asked.text.failed) {
        refused.answered.outcome = BANK_OUTCOME_BAD_ARGUMENTS;
        model_put_requests(want, prefix, &refused.answered, &asked.text);
        return;
    }
    if (!allowed(world, &asked, &refused)) {
        refused.answered.outcome = BANK_OUTCOME_REFUSED;
        refused.answered.iban_len = asked.request.iban_len;
        memcpy(refused.answered.iban, asked.request.iban, BANK_IBAN_MAX);
        model_put_requests(want, prefix, &refused.answered, &refused.named);
        return;
    }
    asked.request.reason_len = (uint16_t)strlen(asked.reason);
    bank_ask_model_put(want, BANK_PAYREQ_REQUEST, &asked.request, sizeof asked.request);
    bank_ask_model_append(want, asked.reason, asked.request.reason_len);
}
