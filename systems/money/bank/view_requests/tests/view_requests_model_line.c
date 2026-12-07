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
        view_card_model_put("nobody");
        return;
    }
    name = money_venue_person_name(state->venue, person);
    if (name.len > 0u) {
        view_card_model_put_bytes(name.ptr, name.len);
        return;
    }
    view_card_model_put("person ");
    model_u64(person);
}

static void closed_by(const rqm_state *state, const money_bank_request *record) {
    rqm_person(state, record->closed_by);
    view_card_model_put(" ");
    model_time(record->closed_utc);
    view_card_model_put(")");
}

void rqm_state_words(const rqm_state *state, const money_bank_request *record) {
    if (record->status == MONEY_BANK_PAID) {
        view_card_model_put("paid ");
        model_date(record->paid_day);
        view_card_model_put(" (marked by ");
        closed_by(state, record);
    } else if (record->status == MONEY_BANK_REQUESTED) {
        view_card_model_put(state->today > record->due_day ? "open, OVERDUE" : "open");
    } else {
        view_card_model_put("cancelled (by ");
        closed_by(state, record);
    }
}

static void payee_names(const wallet_payee *payee) {
    core_str_t friendly = wallet_payee_friendly(payee);
    core_str_t name = wallet_payee_name(payee);
    bool same = friendly.len == name.len && memcmp(friendly.ptr, name.ptr, name.len) == 0;
    if (friendly.len == 0u && name.len == 0u) {
        view_card_model_put("(no name)");
        return;
    }
    view_card_model_put_bytes(friendly.len > 0u ? friendly.ptr : name.ptr, friendly.len > 0u ? friendly.len : name.len);
    if (friendly.len == 0u || name.len == 0u || same) return;
    view_card_model_put(" (saved as ");
    view_card_model_put_bytes(name.ptr, name.len);
    view_card_model_put(")");
}

static void line_head(const rqm_state *state, const money_bank_request *record, core_str_t iban) {
    const wallet_payee *payee = wallet_payee_by_iban(state->wallet, iban);
    view_card_model_put("Request ");
    model_u64(record->request);
    view_card_model_put(" | ");
    rqm_state_words(state, record);
    view_card_model_put(" | ");
    view_card_model_eur(record->amount_cents);
    view_card_model_put(" | ");
    if (payee == NULL) view_card_model_put("not saved in Viva");
    else payee_names(payee);
    view_card_model_put(" | IBAN ");
    view_card_model_put_bytes(iban.ptr, iban.len);
}

static void linked(const rqm_state *state, uint32_t request) {
    uint32_t ids[BANK_INVOICES_MAX];
    size_t count = money_invoices_of_request(state->invoices, request, ids, BANK_INVOICES_MAX);
    if (count > BANK_INVOICES_MAX) count = BANK_INVOICES_MAX;
    if (count == 0u) return;
    view_card_model_put(" | invoices ");
    for (size_t index = 0; index < count; index++) {
        if (index > 0u) view_card_model_put(", ");
        model_u64(ids[index]);
    }
}

void rqm_request_line(const rqm_state *state, const money_bank_request *record) {
    core_str_t reason = rqm_reason(state, record->request);
    line_head(state, record, rqm_iban(record));
    view_card_model_put(" | due ");
    model_date(record->due_day);
    view_card_model_put(" | reason: ");
    if (reason.len == 0u) view_card_model_put("(reason incomplete)");
    else view_card_model_put_bytes(reason.ptr, reason.len);
    linked(state, record->request);
    view_card_model_put(" | by ");
    rqm_person(state, record->requested_by);
    view_card_model_put(" ");
    model_time(record->requested_utc);
    view_card_model_put("\n");
}

static void block_beneficiary(const rqm_state *state, core_str_t iban) {
    const wallet_payee *payee = wallet_payee_by_iban(state->wallet, iban);
    if (payee == NULL) {
        view_card_model_put("  Beneficiary: not saved in the Viva app; add IBAN ");
        view_card_model_put_bytes(iban.ptr, iban.len);
        view_card_model_put(" as a new beneficiary there first.\n");
        return;
    }
    view_card_model_put("  Beneficiary: ");
    payee_names(payee);
    view_card_model_put(", IBAN ");
    view_card_model_put_bytes(iban.ptr, iban.len);
    if ((payee->flags & BANK_BENEFICIARY_ARCHIVED) != 0) view_card_model_put(" (archived in the app; restore it there first)");
    view_card_model_put("\n");
}

void rqm_block(const rqm_state *state, core_str_t iban, int64_t cents, core_str_t reason) {
    block_beneficiary(state, iban);
    view_card_model_put("  Amount: ");
    view_card_model_eur(cents);
    view_card_model_put("\n  Reason: ");
    if (reason.len == 0u) {
        view_card_model_put("(reason incomplete)\n");
        return;
    }
    view_card_model_put_bytes(reason.ptr, reason.len);
    view_card_model_put("\n");
}
