#include <string.h>

#include "systems/club/books/booktool/src/booktool_match.h"

typedef struct {
    size_t n_lines;
    size_t n_cash;
    uint32_t first_line;
    uint32_t first_cash;
} booktool_money_t;

static booktool_failure_t outcome(uint8_t kind, size_t member, uint8_t reason, uint32_t match) {
    booktool_failure_t failure = {kind, (uint8_t)member, reason, match};
    return failure;
}

static int64_t reason_amount(const booktool_run_t *run, const booktool_plan_t *plan, uint32_t match) {
    const recon_match_t *record = recon_match(run->recon, match);
    int64_t balance = record == NULL ? 0 : -record->sum_cents, given = 0, sign;
    if (!booktool_given(plan, RECON_REASON, 0, &given)) return balance;
    sign = booktool_reason_sign(plan->why.reason);
    if (sign == 0) sign = balance < 0 ? -1 : 1;
    return sign * given;
}

static recon_member_t command_of(const booktool_run_t *run, const booktool_plan_t *plan, size_t member,
                                 uint32_t match) {
    recon_member_t command;
    memset(&command, 0, sizeof command);
    command.match = match;
    command.kind = booktool_member_kind(run, member);
    command.person = run->ctx->env.call->person;
    command.decided_utc = run->now_utc;
    if (command.kind != RECON_REASON) {
        command.ref = booktool_member_ref(run, member);
        command.amount_cents = booktool_allocation(run, plan, member);
        return command;
    }
    command.reason = plan->why.reason;
    command.undocumented = plan->why.undocumented;
    command.note_len = (uint8_t)plan->why.note.len;
    command.night = plan->why.night;
    command.payee = plan->why.payee;
    command.amount_cents = reason_amount(run, plan, match);
    return command;
}

static bool send_note(booktool_run_t *run, const booktool_plan_t *plan, uint32_t match) {
    booktool_text_target_t target = {RECON_PUT_TEXT, RECON_TEXT_SET, match, RECON_TEXT_NOTE};
    booktool_result_t stopped = {BOOKTOOL_ANSWERED, 0, 0};
    if (plan->why.note.len == 0) return true;
    return booktool_send_parts(run->ctx, &target, plan->why.note, &stopped);
}

static booktool_failure_t first_refused(const booktool_result_t *result) {
    if (result->outcome == BOOKTOOL_REFUSED) return outcome(BOOKTOOL_FAIL_REJECTED, 0, result->reason, 0);
    return outcome(BOOKTOOL_FAIL_NOT_RECORDED, 0, 0, 0);
}

booktool_failure_t booktool_commit(booktool_run_t *run, const booktool_plan_t *plan, bool *note_ok) {
    uint32_t match = 0;
    size_t member;
    *note_ok = true;
    for (member = 0; member < plan->n_members; member++) {
        recon_member_t command = command_of(run, plan, member, match);
        booktool_result_t result = booktool_submit(run->ctx, RECON_ADD_MEMBER, &command, sizeof command,
                                                   RECON_MEMBER_ADDED);
        if (result.outcome != BOOKTOOL_ANSWERED && member == 0) return first_refused(&result);
        if (result.outcome != BOOKTOOL_ANSWERED) return outcome(BOOKTOOL_FAIL_INCOMPLETE, member, 0, match);
        if (member > 0) continue;
        if (!booktool_fact(run->ctx, &result, RECON_MEMBER_ADDED, &command, sizeof command) || command.match == 0) {
            return outcome(BOOKTOOL_FAIL_NOT_RECORDED, 0, 0, 0);
        }
        match = command.match;
    }
    *note_ok = send_note(run, plan, match);
    return outcome(BOOKTOOL_FAIL_NONE, 0, 0, match);
}

static booktool_money_t money_of(const booktool_run_t *run, const booktool_plan_t *plan) {
    booktool_money_t money = {0, 0, 0, 0};
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        uint32_t ref = booktool_member_ref(run, member);
        if (kind == RECON_LINE && money.n_lines++ == 0) money.first_line = ref;
        if (kind == RECON_CASH && money.n_cash++ == 0) money.first_cash = ref;
    }
    return money;
}

static uint8_t code_of(const booktool_result_t *result) {
    return result->outcome == BOOKTOOL_REFUSED ? result->reason : 0;
}

static void put_bank_note(booktool_run_t *run, uint32_t line, uint32_t match, core_str_t *note) {
    const bankbook_line_t *held = bankbook_line(run->book, line);
    core_buf_t written;
    note->ptr = run->ctx->note;
    note->len = 0;
    if (!core_buf_init(&written, run->ctx->note, sizeof run->ctx->note)) return;
    booktool_put(&written, "bank ");
    booktool_put_label(&written, run->book, held == NULL ? 0 : held->account);
    booktool_put(&written, " line ");
    core_buf_put_u64(&written, line);
    booktool_put(&written, ", match ");
    core_buf_put_u64(&written, match);
    if (!core_buf_overflow(&written)) note->len = core_buf_len(&written);
}

static bool set_payment(booktool_run_t *run, uint32_t invoice, const booktool_money_t *money, uint32_t match,
                        uint8_t *code) {
    booktool_text_target_t target = {INVOICES_PUT_TEXT, INVOICES_TEXT_SET, invoice, INVOICES_FIELD_PERSON_NOTE};
    invoices_payment_t payment;
    booktool_result_t result;
    core_str_t note = {NULL, 0};
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.person = run->ctx->env.call->person;
    payment.decided_utc = run->now_utc;
    payment.paid_by = money->n_lines == 0 ? INVOICES_PAID_BY_LEDGER : INVOICES_PAID_ELSEWHERE;
    payment.reference = money->n_lines == 0 ? money->first_cash : 0;
    if (money->n_lines != 0) put_bank_note(run, money->first_line, match, &note);
    payment.note_len = (uint8_t)note.len;
    result = booktool_submit(run->ctx, INVOICES_SET_PAYMENT, &payment, sizeof payment, INVOICES_PAYMENT_SET);
    *code = code_of(&result);
    if (result.outcome != BOOKTOOL_ANSWERED) return false;
    if (note.len > 0) (void)booktool_send_parts(run->ctx, &target, note, &result);
    return true;
}

static bool linkable(const booktool_money_t *money) {
    if (money->n_lines != 0) return money->n_cash == 0;
    return money->n_cash == 1;
}

static void link_invoice(booktool_run_t *run, size_t member, const booktool_money_t *money, uint32_t match) {
    uint32_t invoice = booktool_member_ref(run, member);
    int64_t gross = invoices_gross_cents(run->invoices, invoice);
    uint8_t code = 0;
    if (gross == 0 || recon_invoice_allocated(run->recon, invoice) != gross || !linkable(money)) return;
    if (invoices_pay_state(run->invoices, run->ledger, &run->ctx->invoice_requests, invoice) != INVOICES_PAY_UNPAID) {
        return;
    }
    if (!set_payment(run, invoice, money, match, &code)) {
        booktool_member_mark(run, member, BOOKTOOL_NOTE_WARNED, code);
        return;
    }
    booktool_member_mark(run, member, money->n_lines == 0 ? BOOKTOOL_NOTE_CASH : BOOKTOOL_NOTE_BANK, 0);
}

static payreq_paid_t paid_of(const booktool_run_t *run, uint32_t request, const booktool_money_t *money) {
    const bankbook_line_t *line = money->n_lines == 0 ? NULL : bankbook_line(run->book, money->first_line);
    const bankbook_account_t *account = line == NULL ? NULL : bankbook_account(run->book, line->account);
    payreq_paid_t paid;
    memset(&paid, 0, sizeof paid);
    paid.request = request;
    paid.marked_by = run->ctx->env.call->person;
    paid.marked_utc = run->now_utc;
    paid.paid_by = PAYREQ_PAID_BY_PERSON;
    paid.paid_day = line != NULL ? line->booked_day : booktool_money_day(run, RECON_CASH, money->first_cash);
    if (account != NULL && account->kind == BANKBOOK_ACCOUNT_ACQUIRER_WALLET) {
        paid.paid_by = PAYREQ_PAID_BY_WALLET;
        memcpy(paid.txn, line->bank_ref, sizeof paid.txn);
    }
    return paid;
}

static void mark_request(booktool_run_t *run, size_t member, const booktool_money_t *money) {
    uint32_t request = booktool_member_ref(run, member);
    payreq_paid_t paid;
    booktool_result_t result;
    if (run->requests == NULL || payreq_status(run->requests, request, NULL) != PAYREQ_REQUESTED) return;
    paid = paid_of(run, request, money);
    result = booktool_submit(run->ctx, PAYREQ_MARK_PAID, &paid, sizeof paid, PAYREQ_PAYMENT_MARKED);
    if (result.outcome == BOOKTOOL_ANSWERED) {
        booktool_member_mark(run, member, BOOKTOOL_NOTE_PAID, 0);
        return;
    }
    booktool_member_mark(run, member, BOOKTOOL_NOTE_WARNED, code_of(&result));
}

void booktool_link(booktool_run_t *run, const booktool_plan_t *plan, uint32_t match) {
    booktool_money_t money = money_of(run, plan);
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        if (kind == RECON_INVOICE) link_invoice(run, member, &money, match);
        if (kind == RECON_REQUEST) mark_request(run, member, &money);
    }
}
