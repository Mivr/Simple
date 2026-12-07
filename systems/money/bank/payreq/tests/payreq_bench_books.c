#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/tests/payreq_bench.h"

static void grow_records(money_invoices_slice *slice, uint32_t invoice) {
    if (slice->n_records < invoice) slice->n_records = invoice;
}

void bench_put_invoice(money_invoices_slice *slice, uint32_t invoice, uint8_t kind) {
    money_invoices_record *record = &slice->records[invoice - 1u];
    grow_records(slice, invoice);
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->kind = kind;
    record->gross_cents = BENCH_AMOUNT;
}

void bench_put_unread(money_invoices_slice *slice, uint32_t invoice) {
    money_invoices_record *record = &slice->records[invoice - 1u];
    grow_records(slice, invoice);
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_NEW;
}

void bench_link_invoice(money_invoices_slice *slice, uint32_t invoice, uint8_t paid_by, uint32_t paid_ref) {
    slice->records[invoice - 1u].paid_by = paid_by;
    slice->records[invoice - 1u].paid_ref = paid_ref;
}

void payreq_bench_put_entry(money_ledger_shared_ledger *ledger, uint32_t entry, bool voided) {
    if (ledger->n_entries < entry) ledger->n_entries = entry;
    memset(&ledger->entries[entry - 1u], 0, sizeof ledger->entries[0]);
    ledger->entries[entry - 1u].amount_cents = BENCH_AMOUNT;
    ledger->entries[entry - 1u].flags = voided ? LEDGER_SHARED_FLAG_VOIDED : 0;
}

void bench_put_request(money_bank_bank *bank, uint32_t request, uint8_t status) {
    money_bank_request *record = &bank->request[request - 1u];
    if (bank->n_requests < request) bank->n_requests = request;
    memset(record, 0, sizeof *record);
    record->request = request;
    record->status = status;
    record->amount_cents = BENCH_AMOUNT;
    record->due_day = payreq_bench_today();
}

void bench_put_viva(money_bank_bank *bank, int32_t night, int64_t amount_cents) {
    money_bank_night *record = &bank->night[bank->n_nights];
    memset(record, 0, sizeof *record);
    record->night = night;
    record->sales = 1;
    record->amount_cents = amount_cents;
    bank->n_nights++;
}

void bench_put_fiscal(money_sales_shared_sales *sales, int32_t night, int64_t card_cents) {
    money_sales_shared_night *record = &sales->nights[sales->n_nights];
    memset(record, 0, sizeof *record);
    record->night = night;
    record->receipts = 1;
    record->card_cents = card_cents;
    sales->n_nights++;
}

void bench_take_up_to(money_bank_bank *bank, money_sales_shared_sales *sales, int64_t utc) {
    if (bank != NULL) bank->taken_up_to_utc = utc;
    if (sales != NULL) sales->taken_up_to_utc = utc;
}
