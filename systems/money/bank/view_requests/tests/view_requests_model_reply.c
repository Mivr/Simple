#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_model.h"
#include "systems/money/bank/view_requests/tests/view_requests_model.h"

static const char *const noun_one[] = {"payment request", "open payment request", "paid payment request", "cancelled payment request"};
static const char *const noun_many[] = {"payment requests", "open payment requests", "paid payment requests", "cancelled payment requests"};
static const uint8_t record_status[] = {0, MONEY_BANK_REQUESTED, MONEY_BANK_PAID, MONEY_BANK_CANCELLED};

typedef struct listing {
    const money_bank_request *page[VIEW_REQUESTS_PAGE];
    size_t got;
    size_t matched;
} listing;

static void collect(const rqm_state *state, const bank_answered_requests *answered, listing *found) {
    uint32_t used = state->bank->n_requests > BANK_REQUESTS_MAX ? BANK_REQUESTS_MAX : state->bank->n_requests;
    uint8_t wanted = record_status[answered->status];
    found->got = 0;
    found->matched = 0;
    for (uint32_t request = used; request > 0u; request--) {
        const money_bank_request *record = &state->bank->request[request - 1u];
        if (wanted != 0u && record->status != wanted) continue;
        if (found->matched >= answered->offset && found->got < VIEW_REQUESTS_PAGE) found->page[found->got++] = record;
        found->matched++;
    }
}

static size_t fit(const rqm_state *state, const listing *found) {
    size_t limit = model_limit(0);
    for (size_t index = 0; index < found->got; index++) {
        size_t mark = model_length();
        rqm_request_line(state, found->page[index]);
        if (model_length() <= limit) continue;
        model_truncate(mark);
        return index;
    }
    return found->got;
}

void rqm_list(const rqm_state *state, const bank_answered_requests *answered) {
    static listing found;
    size_t shown;
    collect(state, answered, &found);
    if (found.matched == 0u) {
        model_put("No ");
        model_put(noun_many[answered->status]);
    } else {
        model_count(found.matched, noun_one[answered->status], noun_many[answered->status]);
    }
    model_put(".\n");
    shown = fit(state, &found);
    if ((size_t)answered->offset + shown >= found.matched) return;
    model_u64(found.matched - answered->offset - shown);
    model_put(" more not shown; call again with offset ");
    model_u64((uint64_t)answered->offset + shown);
    model_put(".\n");
}

void rqm_one(const rqm_state *state, const bank_answered_requests *answered) {
    const money_bank_request *record = &state->bank->request[answered->request - 1u];
    model_put("Request ");
    model_u64(answered->request);
    model_put(": ");
    rqm_state_words(state, record);
    model_put(".\n");
    rqm_request_line(state, record);
    if (record->status != MONEY_BANK_REQUESTED) return;
    model_put("Pay it in the Viva app:\n");
    rqm_block(state, rqm_iban(record), record->amount_cents, rqm_reason(state, answered->request));
}

static const char *link_words(uint8_t reason) {
    switch (reason) {
    case INVOICES_REJECT_UNKNOWN: return "the invoice or the request is not known";
    case INVOICES_REJECT_NOT_PAYABLE: return "it is not a read invoice that can be paid";
    case INVOICES_REJECT_UNUSABLE: return "the request cannot take it";
    case INVOICES_REJECT_ALREADY_LINKED: return "it is already linked to another payment";
    case INVOICES_REJECT_TEXTS_FULL: return "there is no room left for its texts";
    default: return "the link is not valid";
    }
}

static void invoice_lines(const rqm_state *state, const bank_answered_requests *answered) {
    int64_t sum = 0;
    if (answered->invoice_count == 0u) return;
    for (uint32_t index = 0; index < answered->invoice_count; index++) {
        sum = model_add(sum, money_invoices_gross_cents(state->invoices, answered->invoices[index]));
    }
    model_put("Invoices: ");
    for (uint32_t index = 0; index < answered->invoice_count; index++) {
        if (index > 0u) model_put(", ");
        model_u64(answered->invoices[index]);
    }
    model_put(" (together ");
    model_eur(sum);
    model_put(").\n");
    if (sum == answered->amount_cents) return;
    model_put("Warning: the invoices add up to ");
    model_eur(sum);
    model_put(", the request is ");
    model_eur(answered->amount_cents);
    model_put(".\n");
}

static void warnings(const bank_answered_requests *answered) {
    for (uint32_t index = 0; index < answered->invoice_count; index++) {
        if (answered->link_reasons[index] == 0u) continue;
        model_put("Warning: invoice ");
        model_u64(answered->invoices[index]);
        model_put(" was not linked: ");
        model_put(link_words(answered->link_reasons[index]));
        model_put(".\n");
    }
}

void rqm_requested(const rqm_state *state, const bank_answered_requests *answered, core_str_t tail) {
    core_str_t iban = {answered->iban, answered->iban_len};
    model_put("Requested payment ");
    model_u64(answered->request);
    model_put("; not paid yet. Pay it in the Viva app:\n");
    rqm_block(state, iban, answered->amount_cents, tail);
    model_put("Due ");
    model_date(answered->due_day);
    model_put(".\n");
    invoice_lines(state, answered);
    warnings(answered);
    model_put("When it is paid, call mark_payment_paid with request_id ");
    model_u64(answered->request);
    model_put(".\n");
}

void rqm_closed(const rqm_state *state, const bank_answered_requests *answered) {
    bool paid = answered->call.ticket.tool == VIEW_REQUESTS_TOOL_MARK_PAID;
    model_put(paid ? "Marked request " : "Cancelled request ");
    model_u64(answered->request);
    if (paid) {
        model_put(" paid on ");
        model_date(answered->paid_day);
    }
    model_put(".\n");
    rqm_request_line(state, &state->bank->request[answered->request - 1u]);
}
