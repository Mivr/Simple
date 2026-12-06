#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_model.h"
#include "systems/money/bank/view_requests/tests/view_requests_model.h"

core_str_t rqm_iban(const money_bank_request *record) {
    size_t length = record->iban_len > BANK_IBAN_MAX ? (size_t)BANK_IBAN_MAX : record->iban_len;
    return (core_str_t){record->iban, length};
}

core_str_t rqm_reason(const rqm_state *state, uint32_t request) {
    if (payreq_reason_missing(state->reasons, state->bank, request)) return (core_str_t){NULL, 0};
    return payreq_reason_of(state->reasons, state->bank, request);
}

void rqm_person(const rqm_state *state, uint32_t person) {
    core_str_t name;
    if (person == 0u) {
        model_put("nobody");
        return;
    }
    name = money_venue_person_name(state->venue, person);
    if (name.len > 0u) {
        model_put_bytes(name.ptr, name.len);
        return;
    }
    model_put("person ");
    model_u64(person);
}

static void closed_by(const rqm_state *state, const money_bank_request *record) {
    rqm_person(state, record->closed_by);
    model_put(" ");
    model_time(record->closed_utc);
    model_put(")");
}

void rqm_state_words(const rqm_state *state, const money_bank_request *record) {
    if (record->status == MONEY_BANK_PAID) {
        model_put("paid ");
        model_date(record->paid_day);
        model_put(" (marked by ");
        closed_by(state, record);
    } else if (record->status == MONEY_BANK_REQUESTED) {
        model_put(state->today > record->due_day ? "open, OVERDUE" : "open");
    } else {
        model_put("cancelled (by ");
        closed_by(state, record);
    }
}

static void payee_names(const wallet_payee *payee) {
    core_str_t friendly = wallet_payee_friendly(payee);
    core_str_t name = wallet_payee_name(payee);
    bool same = friendly.len == name.len && memcmp(friendly.ptr, name.ptr, name.len) == 0;
    if (friendly.len == 0u && name.len == 0u) {
        model_put("(no name)");
        return;
    }
    model_put_bytes(friendly.len > 0u ? friendly.ptr : name.ptr, friendly.len > 0u ? friendly.len : name.len);
    if (friendly.len == 0u || name.len == 0u || same) return;
    model_put(" (saved as ");
    model_put_bytes(name.ptr, name.len);
    model_put(")");
}

static void line_head(const rqm_state *state, const money_bank_request *record, core_str_t iban) {
    const wallet_payee *payee = wallet_payee_by_iban(state->wallet, iban);
    model_put("Request ");
    model_u64(record->request);
    model_put(" | ");
    rqm_state_words(state, record);
    model_put(" | ");
    model_eur(record->amount_cents);
    model_put(" | ");
    if (payee == NULL) model_put("not saved in Viva");
    else payee_names(payee);
    model_put(" | IBAN ");
    model_put_bytes(iban.ptr, iban.len);
}

static void linked(const rqm_state *state, uint32_t request) {
    uint32_t ids[BANK_INVOICES_MAX];
    size_t count = money_invoices_of_request(state->invoices, request, ids, BANK_INVOICES_MAX);
    if (count > BANK_INVOICES_MAX) count = BANK_INVOICES_MAX;
    if (count == 0u) return;
    model_put(" | invoices ");
    for (size_t index = 0; index < count; index++) {
        if (index > 0u) model_put(", ");
        model_u64(ids[index]);
    }
}

void rqm_request_line(const rqm_state *state, const money_bank_request *record) {
    core_str_t reason = rqm_reason(state, record->request);
    line_head(state, record, rqm_iban(record));
    model_put(" | due ");
    model_date(record->due_day);
    model_put(" | reason: ");
    if (reason.len == 0u) model_put("(reason incomplete)");
    else model_put_bytes(reason.ptr, reason.len);
    linked(state, record->request);
    model_put(" | by ");
    rqm_person(state, record->requested_by);
    model_put(" ");
    model_time(record->requested_utc);
    model_put("\n");
}

static void block_beneficiary(const rqm_state *state, core_str_t iban) {
    const wallet_payee *payee = wallet_payee_by_iban(state->wallet, iban);
    if (payee == NULL) {
        model_put("  Beneficiary: not saved in the Viva app; add IBAN ");
        model_put_bytes(iban.ptr, iban.len);
        model_put(" as a new beneficiary there first.\n");
        return;
    }
    model_put("  Beneficiary: ");
    payee_names(payee);
    model_put(", IBAN ");
    model_put_bytes(iban.ptr, iban.len);
    if ((payee->flags & BANK_BENEFICIARY_ARCHIVED) != 0) model_put(" (archived in the app; restore it there first)");
    model_put("\n");
}

void rqm_block(const rqm_state *state, core_str_t iban, int64_t cents, core_str_t reason) {
    block_beneficiary(state, iban);
    model_put("  Amount: ");
    model_eur(cents);
    model_put("\n  Reason: ");
    if (reason.len == 0u) {
        model_put("(reason incomplete)\n");
        return;
    }
    model_put_bytes(reason.ptr, reason.len);
    model_put("\n");
}
