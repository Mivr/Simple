#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/money/books/planner/src/planner_glue.h"

enum { PLANNER_VALID = 0 };

void planner_notes_clear(planner_run *run) {
    memset(run->scratch->notes, 0, sizeof run->scratch->notes);
    memset(run->scratch->codes, 0, sizeof run->scratch->codes);
}

static void planner_mark(planner_run *run, uint32_t member, uint8_t note, uint8_t code) {
    if (member >= RULES_PLAN_MAX) return;
    run->scratch->notes[member] = note;
    run->scratch->codes[member] = code;
}

static planner_money planner_money_of(const rules_plan *plan, uint32_t match) {
    planner_money money = {.lines = 0, .cash = 0, .first_line = 0, .first_cash = 0, .match = match};
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        if (held->kind == BOOKS_MEMBER_LINE && money.lines++ == 0u) money.first_line = held->ref;
        if (held->kind == BOOKS_MEMBER_CASH && money.cash++ == 0u) money.first_cash = held->ref;
    }
    return money;
}

static bool planner_linkable(const planner_money *money) {
    if (money->lines != 0u) return money->cash == 0u;
    return money->cash == 1u;
}

static bool planner_fully_allocated(const planner_run *run, uint32_t invoice, int64_t gross) {
    const recon_draft *draft = &run->scratch->draft;
    uint32_t count = draft->count < RECON_DRAFT_MAX ? draft->count : RECON_DRAFT_MAX;
    int64_t held = recon_invoice_allocated(run->rules.matches, invoice);
    for (uint32_t position = 0; position < count; position++) {
        const books_recon_member_added *member = &draft->member[position];
        if (member->kind != BOOKS_MEMBER_INVOICE || member->ref != invoice) continue;
        if (!planner_add_checked(held, member->amount_cents, &held)) return false;
    }
    return held == gross;
}

static bool planner_unpaid(const planner_run *run, uint32_t invoice) {
    money_invoices_link link = planner_link_of(run, invoice);
    return money_invoices_pay_state(run->rules.invoices, invoice, &link) == INVOICES_PAY_UNPAID;
}

static void planner_put_label(core_buf_t *written, const bankbook_book *book, uint8_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (held != NULL) {
        core_buf_put(written, held->label, held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX);
        return;
    }
    core_buf_put(written, "account ", 8);
    core_buf_put_u64(written, account);
}

static core_str_t planner_bank_note(planner_run *run, const planner_money *money) {
    const books_bankbook_line_set *line = bankbook_line_of(run->rules.book, money->first_line);
    core_buf_t written;
    core_str_t none = {NULL, 0};
    if (!core_buf_init(&written, run->scratch->bank_note, sizeof run->scratch->bank_note)) return none;
    core_buf_put(&written, "bank ", 5);
    planner_put_label(&written, run->rules.book, line == NULL ? 0u : line->account);
    core_buf_put(&written, " line ", 6);
    core_buf_put_u64(&written, money->first_line);
    core_buf_put(&written, ", match ", 8);
    core_buf_put_u64(&written, money->match);
    return core_buf_overflow(&written) ? none : core_buf_str(&written);
}

static bool planner_wants_link(const planner_run *run, uint32_t invoice, const planner_money *money) {
    int64_t gross = money_invoices_gross_cents(run->rules.invoices, invoice);
    if (gross == 0 || !planner_fully_allocated(run, invoice, gross) || !planner_linkable(money)) return false;
    return planner_unpaid(run, invoice);
}

static void planner_link_invoice(planner_run *run, uint32_t member, uint32_t invoice, const planner_money *money) {
    invoices_set_payment payment = {.invoice = invoice, .reference = 0, .person = run->person, .note_len = 0,
                                    .paid_by = INVOICES_PAID_BY_LEDGER, .reserved = 0};
    core_str_t note = {NULL, 0};
    uint8_t problem;
    if (!planner_wants_link(run, invoice, money)) return;
    if (money->lines == 0u) payment.reference = money->first_cash;
    if (money->lines != 0u) payment.paid_by = INVOICES_PAID_ELSEWHERE;
    if (money->lines != 0u) note = planner_bank_note(run, money);
    payment.note_len = (uint16_t)note.len;
    problem = planner_link_problem(run, &payment);
    (void)planner_emit_set_payment(run->out, &payment, note);
    if (problem != PLANNER_VALID) planner_mark(run, member, PLANNER_NOTE_WARNED, problem);
    if (problem == PLANNER_VALID) planner_mark(run, member, money->lines == 0u ? PLANNER_NOTE_CASH : PLANNER_NOTE_BANK, 0);
}

static bank_payreq_payment_marked planner_paid_of(const planner_run *run, uint32_t request, const planner_money *money) {
    const books_bankbook_line_set *line = money->lines == 0u ? NULL : bankbook_line_of(run->rules.book, money->first_line);
    const books_bankbook_account_set *account = line == NULL ? NULL : bankbook_account(run->rules.book, line->account);
    bank_payreq_payment_marked paid;
    memset(&paid, 0, sizeof paid);
    paid.request = request;
    paid.marked_by = run->person;
    paid.paid_by = BANK_PAID_BY_PERSON;
    paid.paid_day = line != NULL ? line->booked_day : rules_money_day(&run->rules, BOOKS_MEMBER_CASH, money->first_cash);
    if (account == NULL || account->kind != BOOKS_ACCOUNT_ACQUIRER_WALLET) return paid;
    paid.paid_by = BANK_PAID_BY_WALLET;
    memcpy(paid.txn, line->bank_ref, sizeof paid.txn);
    return paid;
}

static void planner_mark_request(planner_run *run, uint32_t member, uint32_t request, const planner_money *money) {
    int32_t paid_day = 0;
    bank_payreq_payment_marked paid;
    bank_payreq_rejected rejected;
    uint8_t problem;
    if (money_bank_request_state(run->rules.bank, request, &paid_day) != MONEY_BANK_REQUESTED) return;
    paid = planner_paid_of(run, request, money);
    problem = planner_paid_problem(run, &paid);
    if (problem == PLANNER_VALID) {
        (void)planner_emit_payment_marked(run->out, &paid);
        planner_mark(run, member, PLANNER_NOTE_PAID, 0);
        return;
    }
    memset(&rejected, 0, sizeof rejected);
    rejected.request = request;
    rejected.command = BANK_PAYREQ_COMMAND_MARK_PAID;
    rejected.reason = problem;
    (void)planner_emit_payreq_rejected(run->out, &rejected);
    planner_mark(run, member, PLANNER_NOTE_WARNED, problem);
}

void planner_link(planner_run *run, const rules_plan *plan, uint32_t match) {
    planner_money money = planner_money_of(plan, match);
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        if (held->kind == BOOKS_MEMBER_INVOICE) planner_link_invoice(run, member, held->ref, &money);
        if (held->kind == BOOKS_MEMBER_REQUEST) planner_mark_request(run, member, held->ref, &money);
    }
}

static bool planner_cash_of_plan(const rules_plan *plan, uint32_t entry) {
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        if (plan->members[member].kind == BOOKS_MEMBER_CASH && plan->members[member].ref == entry) return true;
    }
    return false;
}

static bool planner_names_match(core_str_t note, uint32_t match) {
    char tail[PLANNER_BANK_NOTE_BYTES];
    core_buf_t written;
    core_str_t expected;
    if (note.len < 5u || memcmp(note.ptr, "bank ", 5u) != 0 || !core_buf_init(&written, tail, sizeof tail)) return false;
    core_buf_put(&written, ", match ", 8);
    core_buf_put_u64(&written, match);
    expected = core_buf_str(&written);
    return note.len > expected.len && memcmp(note.ptr + note.len - expected.len, expected.ptr, expected.len) == 0;
}

static uint8_t planner_made_link(const planner_run *run, const rules_plan *plan, uint32_t invoice, uint32_t match) {
    const money_invoices_record *record = money_invoices_record_of(run->rules.invoices, invoice);
    core_str_t note;
    if (record == NULL) return PLANNER_NOTE_NONE;
    if (record->paid_by == INVOICES_PAID_BY_LEDGER && planner_cash_of_plan(plan, record->paid_ref)) return PLANNER_NOTE_CASH;
    if (record->paid_by != INVOICES_PAID_ELSEWHERE) return PLANNER_NOTE_NONE;
    note = money_invoices_text_of(run->rules.invoices, invoice, INVOICES_FIELD_PERSON_NOTE);
    return planner_names_match(note, match) ? PLANNER_NOTE_REMOVED : PLANNER_NOTE_NONE;
}

static void planner_unlink_invoice(planner_run *run, const rules_plan *plan, uint32_t member, uint32_t match) {
    uint32_t invoice = plan->members[member].ref;
    uint8_t made = planner_made_link(run, plan, invoice, match), problem;
    invoices_set_payment payment = {.invoice = invoice, .reference = 0, .person = run->person, .note_len = 0,
                                    .paid_by = INVOICES_PAID_BY_NONE, .reserved = 0};
    core_str_t none = {NULL, 0};
    if (made == PLANNER_NOTE_NONE) return;
    problem = planner_unlink_problem(run, &payment);
    (void)planner_emit_set_payment(run->out, &payment, none);
    planner_mark(run, member, problem == PLANNER_VALID ? made : PLANNER_NOTE_WARNED, problem);
}

void planner_unlink(planner_run *run, const rules_plan *plan, uint32_t match) {
    for (uint32_t member = 0; member < planner_members_used(plan); member++) {
        if (plan->members[member].kind == BOOKS_MEMBER_INVOICE) planner_unlink_invoice(run, plan, member, match);
    }
}
