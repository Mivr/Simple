#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/planner/src/planner_glue.h"

enum { PLANNER_VALID = 0 };

static uint8_t planner_request_status(const planner_run *run, uint32_t request) {
    int32_t paid_day = 0;
    switch (money_bank_request_state(run->rules.bank, request, &paid_day)) {
    case MONEY_BANK_REQUESTED: return MONEY_INVOICES_REQUEST_REQUESTED;
    case MONEY_BANK_PAID: return MONEY_INVOICES_REQUEST_PAID;
    case MONEY_BANK_CANCELLED: return MONEY_INVOICES_REQUEST_CANCELLED;
    default: return MONEY_INVOICES_REQUEST_UNKNOWN;
    }
}

money_invoices_link planner_link_of(const planner_run *run, uint32_t invoice) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_UNKNOWN, .entry_live = 0};
    const money_invoices_record *record = money_invoices_record_of(run->rules.invoices, invoice);
    const money_ledger_shared_record *entry;
    if (record == NULL) return link;
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) link.request_status = planner_request_status(run, record->paid_ref);
    if (record->paid_by != INVOICES_PAID_BY_LEDGER) return link;
    entry = money_ledger_shared_entry(run->rules.ledger, record->paid_ref);
    link.entry_live = entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) == 0 ? 1u : 0u;
    return link;
}

static bool planner_payment_fields_ok(const planner_run *run, const invoices_set_payment *payment) {
    bool needs = payment->paid_by == INVOICES_PAID_BY_REQUEST || payment->paid_by == INVOICES_PAID_BY_LEDGER;
    if (payment->paid_by > INVOICES_PAID_ELSEWHERE || payment->person == 0u || run->seconds <= 0) return false;
    if (needs ? payment->reference == 0u : payment->reference != 0u) return false;
    if (payment->paid_by != INVOICES_PAID_ELSEWHERE) return payment->note_len == 0u;
    return payment->note_len >= 1u && payment->note_len <= INVOICES_NOTE_MAX;
}

static bool planner_entry_usable(const planner_run *run, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(run->rules.ledger, entry);
    return record != NULL && (record->flags & LEDGER_SHARED_FLAG_VOIDED) == 0 && record->direction == LEDGER_SHARED_OUT;
}

static uint32_t planner_text_free(const planner_run *run) {
    money_invoices_space space;
    if (!money_invoices_space_of(run->rules.invoices, &space)) return 0;
    return space.text_free;
}

static uint8_t planner_room_problem(const planner_run *run, const invoices_set_payment *payment) {
    uint32_t capacity = money_invoices_text_capacity(run->rules.invoices, payment->invoice, INVOICES_FIELD_PERSON_NOTE);
    uint32_t need = payment->note_len > capacity ? payment->note_len : 0u;
    return planner_text_free(run) < need ? INVOICES_REJECT_TEXTS_FULL : PLANNER_VALID;
}

static uint8_t planner_link_known(const planner_run *run, const invoices_set_payment *payment,
                                  const money_invoices_record *record) {
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (payment->paid_by != INVOICES_PAID_BY_LEDGER) return PLANNER_VALID;
    return money_ledger_shared_entry(run->rules.ledger, payment->reference) == NULL ? INVOICES_REJECT_UNKNOWN
                                                                                    : PLANNER_VALID;
}

static bool planner_same_link(const money_invoices_record *record, const invoices_set_payment *payment) {
    if (payment->paid_by == INVOICES_PAID_ELSEWHERE) return false;
    return record->paid_by == payment->paid_by && record->paid_ref == payment->reference;
}

static uint8_t planner_link_standing(const planner_run *run, const invoices_set_payment *payment,
                                     const money_invoices_record *record) {
    money_invoices_link link = planner_link_of(run, payment->invoice);
    if (money_invoices_state_of(run->rules.invoices, payment->invoice) != INVOICES_READ) return INVOICES_REJECT_NOT_PAYABLE;
    if (record->kind == INVOICES_KIND_CREDIT_NOTE) return INVOICES_REJECT_NOT_PAYABLE;
    if (payment->paid_by == INVOICES_PAID_BY_LEDGER && !planner_entry_usable(run, payment->reference)) {
        return INVOICES_REJECT_UNUSABLE;
    }
    if (money_invoices_link_live(run->rules.invoices, payment->invoice, &link)) return INVOICES_REJECT_ALREADY_LINKED;
    return planner_room_problem(run, payment);
}

uint8_t planner_link_problem(const planner_run *run, const invoices_set_payment *payment) {
    const money_invoices_record *record = money_invoices_record_of(run->rules.invoices, payment->invoice);
    uint8_t problem;
    if (!planner_payment_fields_ok(run, payment)) return INVOICES_REJECT_BAD_FIELD;
    problem = planner_link_known(run, payment, record);
    if (problem != PLANNER_VALID) return problem;
    if (planner_same_link(record, payment)) return PLANNER_VALID;
    return planner_link_standing(run, payment, record);
}

uint8_t planner_unlink_problem(const planner_run *run, const invoices_set_payment *payment) {
    const money_invoices_record *record = money_invoices_record_of(run->rules.invoices, payment->invoice);
    uint8_t status;
    if (!planner_payment_fields_ok(run, payment)) return INVOICES_REJECT_BAD_FIELD;
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (record->paid_by == INVOICES_PAID_BY_NONE) return INVOICES_REJECT_NOT_LINKED;
    if (record->paid_by != INVOICES_PAID_BY_REQUEST) return PLANNER_VALID;
    status = planner_request_status(run, record->paid_ref);
    if (status == MONEY_INVOICES_REQUEST_REQUESTED || status == MONEY_INVOICES_REQUEST_PAID) {
        return INVOICES_REJECT_REQUEST_ACTIVE;
    }
    return PLANNER_VALID;
}

static bool planner_txn_zero(const uint8_t *txn) {
    for (uint32_t index = 0; index < BANK_ID_BYTES; index++) {
        if (txn[index] != 0u) return false;
    }
    return true;
}

uint8_t planner_paid_problem(const planner_run *run, const bank_payreq_payment_marked *marked) {
    const money_bank_request *record = money_bank_request_of(run->rules.bank, marked->request);
    bool wallet = marked->paid_by == BANK_PAID_BY_WALLET;
    if (marked->marked_by == 0u || wallet == planner_txn_zero(marked->txn)) return BANK_PAYREQ_REJECT_BAD_FIELD;
    if (record == NULL) return BANK_PAYREQ_REJECT_UNKNOWN;
    if (record->status != MONEY_BANK_REQUESTED) return BANK_PAYREQ_REJECT_NOT_REQUESTED;
    if (run->seconds <= 0 || marked->paid_day < BOOKS_DAY_MIN || marked->paid_day > BOOKS_DAY_MAX) {
        return BANK_PAYREQ_REJECT_BAD_DATE;
    }
    if (marked->paid_day > eutime_local_day(run->seconds, PLANNER_LOCAL_OFFSET_S)) return BANK_PAYREQ_REJECT_BAD_DATE;
    return PLANNER_VALID;
}
