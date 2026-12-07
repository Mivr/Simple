#include "systems/money/books/view_match/tests/view_match_model.h"

static const char *const request_words[] = {"unknown", "requested", "paid", "cancelled"};

static void invoice_text(core_str_t value, const char *missing) {
    if (value.len == 0u) match_model_put(missing); else model_put_bytes(value.ptr, value.len);
}

static void invoice_line(const model_state *state, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(state->invoices, invoice);
    int64_t open = match_model_subtract(money_invoices_gross_cents(state->invoices, invoice),
                                  recon_invoice_allocated(state->matches, invoice));
    match_model_put("Invoice ");
    match_model_u64(invoice);
    match_model_put(" | ");
    invoice_text(money_invoices_text_of(state->invoices, invoice, INVOICES_FIELD_SUPPLIER), "(supplier not read)");
    match_model_put(" | ");
    invoice_text(money_invoices_text_of(state->invoices, invoice, INVOICES_FIELD_NUMBER), "none");
    match_model_put(" | ");
    if (record == NULL || record->gross_cents == 0) match_model_put("gross not read");
    else match_model_money(record->gross_cents, record->currency);
    match_model_put(" | now ");
    model_eur(open);
    match_model_put(" open\n");
}

static void request_line(const model_state *state, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(state->bank, request);
    money_bank_request_status status = money_bank_request_state(state->bank, request, NULL);
    match_model_put("Request ");
    match_model_u64(request);
    match_model_put(" | ");
    model_eur(record == NULL ? 0 : record->amount_cents);
    match_model_put(" | ");
    match_model_put(request_words[status <= MONEY_BANK_CANCELLED ? status : 0]);
    match_model_put("\n");
}

static void person(const model_state *state, uint32_t who) {
    core_str_t name;
    if (who == 0u) {
        match_model_put("nobody");
        return;
    }
    name = money_venue_person_name(state->venue, who);
    if (name.len > 0u) {
        model_put_bytes(name.ptr, name.len);
        return;
    }
    match_model_put("person ");
    match_model_u64(who);
}

void model_why_words(const model_state *state, const model_why *why) {
    core_str_t reason = recon_reason_name(why->reason);
    model_put_bytes(reason.ptr, reason.len);
    if (why->undocumented != 0u) {
        core_str_t class_name = recon_undocumented_name(why->undocumented);
        match_model_put(" ");
        model_put_bytes(class_name.ptr, class_name.len);
    }
    if (why->night != 0) {
        match_model_put(" night ");
        match_model_date(why->night);
    }
    if (why->payee == 0u) return;
    match_model_put(" payee ");
    person(state, why->payee);
}

void model_reason_line(const model_state *state, const recon_member *member) {
    model_why why = {member->reason, member->undocumented, member->night, member->payee};
    match_model_put("Reason ");
    model_why_words(state, &why);
    match_model_put(" ");
    model_eur(member->amount_cents);
    match_model_put("\n");
}

void model_documents(const model_state *state, const recon_member *const *members, size_t count) {
    for (size_t place = 0; place < count; place++) model_money_line(state, members[place]->kind, members[place]->ref);
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_INVOICE) invoice_line(state, members[place]->ref);
    }
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_REQUEST) request_line(state, members[place]->ref);
    }
}

void model_invoice_line_of(const model_state *state, uint32_t invoice) {
    invoice_line(state, invoice);
}

void model_request_line_of(const model_state *state, uint32_t request) {
    request_line(state, request);
}

static uint32_t first_cash(const rules_plan *plan) {
    for (uint32_t member = 0; member < plan->count && member < RULES_PLAN_MAX; member++) {
        if (plan->members[member].kind == BOOKS_MEMBER_CASH) return plan->members[member].ref;
    }
    return 0;
}

void model_note(const rules_plan *plan, uint32_t member, uint8_t note, uint32_t match) {
    uint32_t ref;
    (void)match;
    if (member >= plan->count || member >= RULES_PLAN_MAX) return;
    ref = plan->members[member].ref;
    if (note == PLANNER_NOTE_BANK) {
        match_model_put("Invoice ");
        match_model_u64(ref);
        match_model_put(" is now marked paid by bank (it had no payment link).\n");
    } else if (note == PLANNER_NOTE_CASH) {
        match_model_put("Invoice ");
        match_model_u64(ref);
        match_model_put(" is now linked to cash entry ");
        match_model_u64(first_cash(plan));
        match_model_put(".\n");
    } else if (note == PLANNER_NOTE_PAID) {
        match_model_put("Request ");
        match_model_u64(ref);
        match_model_put(" is now marked paid.\n");
    }
}

void model_warning(const rules_plan *plan, uint32_t member, uint8_t note, uint8_t code) {
    bool invoice;
    if (member >= plan->count || member >= RULES_PLAN_MAX || note != PLANNER_NOTE_WARNED) return;
    invoice = plan->members[member].kind == BOOKS_MEMBER_INVOICE;
    match_model_put(invoice ? "Warning: invoice " : "Warning: request ");
    match_model_u64(plan->members[member].ref);
    match_model_put(invoice ? " was not linked (reason " : " was not marked paid (reason ");
    match_model_u64(code);
    match_model_put(").\n");
}

void model_removed(const rules_plan *plan, uint32_t member, uint8_t note, uint32_t match) {
    if (member >= plan->count || member >= RULES_PLAN_MAX) return;
    if (note != PLANNER_NOTE_CASH && note != PLANNER_NOTE_REMOVED) return;
    match_model_put("Removed the payment link of invoice ");
    match_model_u64(plan->members[member].ref);
    if (note == PLANNER_NOTE_REMOVED) {
        match_model_put(" (paid by bank, match ");
    } else {
        match_model_put(" (cash entry ");
        match_model_u64(first_cash(plan));
        match_model_put(", match ");
    }
    match_model_u64(match);
    match_model_put(").\n");
}

void model_removal_warning(const rules_plan *plan, uint32_t member, uint8_t note, uint8_t code) {
    if (member >= plan->count || member >= RULES_PLAN_MAX || note != PLANNER_NOTE_WARNED) return;
    match_model_put("Warning: the payment link of invoice ");
    match_model_u64(plan->members[member].ref);
    match_model_put(" was not removed (reason ");
    match_model_u64(code);
    match_model_put(").\n");
}

void model_plan_of(rules_plan *plan, const recon_member *const *members, size_t count) {
    rules_plan_clear(plan);
    for (size_t place = 0; place < count && place < RULES_PLAN_MAX; place++) {
        plan->members[place].kind = members[place]->kind;
        plan->members[place].ref = members[place]->ref;
        plan->count++;
    }
}

size_t model_members(const model_state *state, uint32_t match, const recon_member **members) {
    size_t count = recon_members_of(state->matches, match, members, RECON_MATCH_MEMBERS_MAX);
    return count < RECON_MATCH_MEMBERS_MAX ? count : RECON_MATCH_MEMBERS_MAX;
}
