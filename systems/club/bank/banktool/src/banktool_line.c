#include "systems/club/bank/banktool/src/banktool_internal.h"

core_str_t banktool_record_iban(const payreq_record_t *record) {
    core_str_t iban = {record->iban, record->iban_len};
    if (iban.len > WALLET_IBAN_MAX) iban.len = WALLET_IBAN_MAX;
    return iban;
}

void banktool_put_payee(core_buf_t *text, const wallet_payee_t *payee) {
    core_str_t friendly = wallet_payee_friendly(payee), name = wallet_payee_name(payee);
    if (friendly.len == 0 && name.len == 0) {
        banktool_put(text, "(no name)");
        return;
    }
    banktool_put_str(text, friendly.len > 0 ? friendly : name);
    if (friendly.len == 0 || name.len == 0 || core_str_eq(friendly, name)) return;
    banktool_put(text, " (saved as ");
    banktool_put_str(text, name);
    core_buf_put_char(text, ')');
}

static void put_closed_by(core_buf_t *text, const banktool_run_t *run, const payreq_record_t *record) {
    banktool_put_person(text, run, record->closed_by);
    core_buf_put_char(text, ' ');
    banktool_put_time(text, record->closed_utc);
    core_buf_put_char(text, ')');
}

void banktool_put_state(core_buf_t *text, const banktool_run_t *run, const payreq_record_t *record) {
    if (record->status == PAYREQ_PAID) {
        banktool_put(text, "paid ");
        banktool_put_date(text, record->paid_day);
        banktool_put(text, " (marked by ");
        put_closed_by(text, run, record);
    } else if (record->status == PAYREQ_CANCELLED) {
        banktool_put(text, "cancelled (by ");
        put_closed_by(text, run, record);
    } else {
        banktool_put(text, run->today > record->due_day ? "open, OVERDUE" : "open");
    }
}

static void put_beneficiary(core_buf_t *text, const banktool_run_t *run, core_str_t iban) {
    const wallet_payee_t *payee = wallet_payee_by_iban(run->wallet, iban);
    if (payee == NULL) {
        banktool_put(text, "not saved in Viva");
        return;
    }
    banktool_put_payee(text, payee);
}

static void put_reason(core_buf_t *text, const banktool_run_t *run, uint32_t request) {
    banktool_put(text, " | reason: ");
    if (!payreq_reason_complete(run->texts, request)) {
        banktool_put(text, "(reason incomplete)");
        return;
    }
    banktool_put_str(text, payreq_reason(run->texts, request));
}

static void put_invoices(core_buf_t *text, const banktool_run_t *run, uint32_t request) {
    size_t count = invoices_of_request(run->invoices, request, run->ctx->invoices, BANKTOOL_INVOICES_MAX);
    if (count == 0) return;
    banktool_put(text, " | invoices ");
    banktool_put_ids(text, run->ctx->invoices, count);
}

void banktool_put_request_line(core_buf_t *text, const banktool_run_t *run, const payreq_record_t *record) {
    core_str_t iban = banktool_record_iban(record);
    banktool_put(text, "Request ");
    banktool_put_u64(text, record->request);
    banktool_put(text, " | ");
    banktool_put_state(text, run, record);
    banktool_put(text, " | ");
    banktool_put_cents(text, record->amount_cents);
    banktool_put(text, " | ");
    put_beneficiary(text, run, iban);
    banktool_put(text, " | IBAN ");
    banktool_put_str(text, iban);
    banktool_put(text, " | due ");
    banktool_put_date(text, record->due_day);
    put_reason(text, run, record->request);
    put_invoices(text, run, record->request);
    banktool_put(text, " | by ");
    banktool_put_person(text, run, record->requested_by);
    core_buf_put_char(text, ' ');
    banktool_put_time(text, record->requested_utc);
    core_buf_put_char(text, '\n');
}

static void put_block_beneficiary(core_buf_t *text, const banktool_run_t *run, core_str_t iban) {
    const wallet_payee_t *payee = wallet_payee_by_iban(run->wallet, iban);
    if (payee == NULL) {
        banktool_put(text, "  Beneficiary: not saved in the Viva app; add IBAN ");
        banktool_put_str(text, iban);
        banktool_put_line(text, " as a new beneficiary there first.");
        return;
    }
    banktool_put(text, "  Beneficiary: ");
    banktool_put_payee(text, payee);
    banktool_put(text, ", IBAN ");
    banktool_put_str(text, iban);
    if ((payee->flags & WALLET_BENEFICIARY_ARCHIVED) != 0) {
        banktool_put(text, " (archived in the app; restore it there first)");
    }
    core_buf_put_char(text, '\n');
}

void banktool_put_pay_block(core_buf_t *text, const banktool_run_t *run, core_str_t iban, int64_t cents,
                            core_str_t reason) {
    put_block_beneficiary(text, run, iban);
    banktool_put(text, "  Amount: ");
    banktool_put_cents(text, cents);
    banktool_put(text, "\n  Reason: ");
    if (reason.len == 0) {
        banktool_put_line(text, "(reason incomplete)");
        return;
    }
    banktool_put_str(text, reason);
    core_buf_put_char(text, '\n');
}
