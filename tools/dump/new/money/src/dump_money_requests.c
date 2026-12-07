#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static void request_fields(dump_new_writer *writer, const money_bank_request *record) {
    dump_new_unsigned(writer, "requested_by", record->requested_by);
    dump_new_signed(writer, "requested", record->requested_utc);
    dump_new_signed(writer, "amount", record->amount_cents);
    dump_new_signed(writer, "due_day", record->due_day);
    dump_new_signed(writer, "paid_day", record->paid_day);
    dump_new_unsigned(writer, "closed_by", record->closed_by);
    dump_new_signed(writer, "closed", record->closed_utc);
    dump_new_unsigned(writer, "status", record->status);
    dump_new_unsigned(writer, "paid_by", record->paid_by);
}

static void print_request(dump_new_writer *writer, const money_bank_bank *bank, const payreq_reasons *reasons,
                          uint32_t number) {
    const money_bank_request *record = money_bank_request_of(bank, number);
    if (record == NULL) return;
    dump_new_begin(writer, "bank.request");
    dump_new_unsigned(writer, "id", number);
    request_fields(writer, record);
    dump_new_string(writer, "iban", dump_money_bounded(record->iban, record->iban_len, BANK_IBAN_MAX));
    dump_new_hex(writer, "txn", record->txn, BANK_ID_BYTES);
    dump_new_string(writer, "reason", payreq_reason_of(reasons, bank, number));
    dump_new_end(writer);
}

static uint64_t refused_texts(const money_bank_bank *bank, const payreq_reasons *reasons) {
    return (uint64_t)bank->n_reason_refused + reasons->n_refused;
}

void dump_money_requests(dump_new_writer *writer) {
    const money_bank_bank *bank = dump_new_state_of(writer, "money.bank", sizeof(money_bank_bank));
    const payreq_reasons *reasons = dump_new_state_of(writer, "bank.payreq_reasons", sizeof(payreq_reasons));
    size_t count;
    if (bank == NULL || reasons == NULL) return;
    count = dump_money_clamp(bank->n_requests, MONEY_BANK_REQUESTS_CAP);
    for (uint32_t number = 1; number <= count && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        print_request(writer, bank, reasons, number);
    }
    dump_new_begin(writer, "bank.request_counts");
    dump_new_unsigned(writer, "requests", bank->n_requests);
    dump_new_unsigned(writer, "rejected", bank->n_request_rejected);
    dump_new_unsigned(writer, "refused", refused_texts(bank, reasons));
    dump_new_end(writer);
}
