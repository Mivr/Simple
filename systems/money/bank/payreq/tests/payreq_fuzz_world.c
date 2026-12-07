#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/tests/payreq_fuzz_input.h"

enum { SMALL_IDS = 8, NIGHT_SPREAD = 18, PLACES = 8, IBANS = 8, WORD = 64 };

static const char *const ibans[IBANS] = {
    "BG92PRQX40017766554433", "DE26700222004400556677", "NL62TSTB0123987654", "MT55PRQX99001234567890ABCDEFGHIJKL",
    "BG93PRQX40017766554433", "bg92prqx40017766554433", "BG92PRQX4001", "BG92-PRQX4001776655443",
};

static uint32_t larger(uint32_t current, uint32_t wanted) {
    return current > wanted ? current : wanted;
}

static int32_t tonight_of(int64_t time_us) {
    int64_t now_s = 0;
    if (!model_now_s(time_us, &now_s) || now_s > (int64_t)UINT32_MAX) now_s = BENCH_NOW_S;
    return eutime_night(now_s, PAYREQ_UTC_OFFSET_S);
}

static int64_t taken_up_to(fuzz_reader *input, int64_t time_us) {
    uint8_t choice = payreq_fuzz_byte(input) % 5u;
    if (choice == 0u) return INT64_MIN;
    if (choice == 1u) return INT64_MAX;
    if (choice == 2u) return fuzz_i64(input);
    return eutime_night_start_utc(tonight_of(time_us) - (int32_t)(choice - 3u), PAYREQ_UTC_OFFSET_S);
}

static int32_t night_near(fuzz_reader *input, int64_t time_us) {
    uint8_t choice = payreq_fuzz_byte(input);
    if (choice == 0u) return INT32_MIN;
    if (choice == 1u) return BANK_DAY_MAX + 1;
    return tonight_of(time_us) - (int32_t)(choice % NIGHT_SPREAD);
}

static void place_request(fuzz_reader *input, int64_t time_us) {
    money_bank_bank *bank = payreq_direct_bank();
    uint32_t request = payreq_fuzz_byte(input) % 4u == 0u ? BANK_REQUESTS_MAX : payreq_fuzz_byte(input) % SMALL_IDS + 1u;
    money_bank_request *record = &bank->request[request - 1u];
    record->request = request;
    record->status = payreq_fuzz_byte(input) % 5u;
    record->due_day = payreq_fuzz_day(input, time_us);
    record->amount_cents = (int32_t)payreq_fuzz_cents(input);
    bank->n_requests = larger(bank->n_requests, request);
}

static void place_counts(fuzz_reader *input) {
    static const uint32_t requests[] = {0, BANK_REQUESTS_MAX - 1u, BANK_REQUESTS_MAX, UINT32_MAX};
    static const uint32_t pools[] = {MONEY_BANK_REASON_POOL_BYTES - 20u, MONEY_BANK_REASON_POOL_BYTES - 1u,
                                     MONEY_BANK_REASON_POOL_BYTES, UINT32_MAX};
    money_bank_bank *bank = payreq_direct_bank();
    bank->n_requests = payreq_fuzz_byte(input) % 2u == 0u ? payreq_fuzz_byte(input) % SMALL_IDS : requests[payreq_fuzz_byte(input) % 4u];
    bank->reasons_used = pools[payreq_fuzz_byte(input) % 4u];
    if (payreq_fuzz_byte(input) % 2u == 0u) bank->n_nights = UINT32_MAX;
    if (payreq_fuzz_byte(input) % 2u == 0u) payreq_direct_sales()->n_nights = UINT32_MAX;
}

static void place_viva(fuzz_reader *input, int64_t time_us) {
    money_bank_bank *bank = payreq_direct_bank();
    uint32_t position = bank->n_nights < MONEY_BANK_NIGHTS_CAP ? bank->n_nights : 0u;
    memset(&bank->night[position], 0, sizeof bank->night[position]);
    bank->night[position].night = night_near(input, time_us);
    bank->night[position].amount_cents = payreq_fuzz_cents(input);
    if (bank->n_nights < MONEY_BANK_NIGHTS_CAP) bank->n_nights++;
    bank->taken_up_to_utc = taken_up_to(input, time_us);
}

static void place_fiscal(fuzz_reader *input, int64_t time_us) {
    money_sales_shared_sales *sales = payreq_direct_sales();
    uint32_t position = sales->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP ? sales->n_nights : 0u;
    memset(&sales->nights[position], 0, sizeof sales->nights[position]);
    sales->nights[position].night = night_near(input, time_us);
    sales->nights[position].card_cents = payreq_fuzz_cents(input);
    sales->nights[position].source = payreq_fuzz_byte(input) % 3u;
    if (sales->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP) sales->n_nights++;
    sales->taken_up_to_utc = taken_up_to(input, time_us);
}

static void place_invoice(fuzz_reader *input) {
    money_invoices_slice *slice = payreq_direct_invoices();
    uint32_t invoice = payreq_fuzz_byte(input) % 4u == 0u ? INVOICES_ID_MAX : payreq_fuzz_byte(input) % SMALL_IDS + 1u;
    money_invoices_record *record = &slice->records[invoice - 1u];
    record->verdict = payreq_fuzz_byte(input) % 3u;
    record->corrected = payreq_fuzz_byte(input) % 2u;
    record->reader_state = payreq_fuzz_byte(input) % 6u;
    record->kind = payreq_fuzz_byte(input) % 5u;
    record->paid_by = payreq_fuzz_byte(input) % 5u;
    record->paid_ref = fuzz_request_id(input);
    slice->n_records = payreq_fuzz_byte(input) % 8u == 0u ? UINT32_MAX : larger(slice->n_records, invoice);
}

static void place_entry(fuzz_reader *input) {
    money_ledger_shared_ledger *ledger = direct_ledger();
    uint32_t entry = payreq_fuzz_byte(input) % SMALL_IDS + 1u;
    ledger->entries[entry - 1u].flags = payreq_fuzz_byte(input) % 2u == 0u ? LEDGER_SHARED_FLAG_VOIDED : 0u;
    ledger->n_entries = payreq_fuzz_byte(input) % 8u == 0u ? UINT32_MAX : larger(ledger->n_entries, entry);
}

static void place_raises(fuzz_reader *input) {
    payreq_raises *raises = &direct_payreq()->raises;
    uint8_t slot = payreq_fuzz_byte(input) % PAYREQ_PENDING_CAP;
    uint8_t subject[BANK_SUBJECT_BYTES];
    uint16_t kind = fuzz_notify_kind(input);
    payreq_fuzz_subject(input, kind, subject);
    raises->pending[slot].kind = kind;
    memcpy(&raises->pending[slot].subject, subject, sizeof raises->pending[slot].subject);
    raises->pending[slot].seq = payreq_fuzz_byte(input) % 4u != 3u ? payreq_fuzz_byte(input) % 4u + 1u : (uint64_t)fuzz_i64(input);
    raises->pending[slot].used = payreq_fuzz_byte(input) % 4u == 3u ? 0u : 1u;
    raises->requests[payreq_fuzz_byte(input) % PAYREQ_REQUEST_WORDS] |= (uint64_t)1 << (payreq_fuzz_byte(input) % WORD);
    raises->nights[payreq_fuzz_byte(input) % PAYREQ_NIGHT_WORDS] |= (uint64_t)1 << (payreq_fuzz_byte(input) % WORD);
}

void payreq_fuzz_place(fuzz_reader *input, int64_t time_us) {
    switch (payreq_fuzz_byte(input) % PLACES) {
    case 0: place_request(input, time_us); break;
    case 1: place_counts(input); break;
    case 2: place_viva(input, time_us); break;
    case 3: place_fiscal(input, time_us); break;
    case 4: place_invoice(input); break;
    case 5: place_entry(input); break;
    case 6: place_raises(input); break;
    default: place_request(input, time_us); break;
    }
}

static void make_call(fuzz_reader *input, call_request *call) {
    uint8_t choice = payreq_fuzz_byte(input) % 24u;
    if (choice == 18u) call->ticket.caller = 0;
    if (choice == 19u) call->address.slot = CALL_SLOT_MAX + 1u;
    if (choice == 20u) call->address.system = 0;
    if (choice == 21u) call->args_bytes = CALL_ARGS_MAX + 1u;
    if (choice == 22u) call->ticket.tool = CALL_TOOL_MAX + 1u;
    if (choice == 23u) call->ticket.reserved = 1;
}

static void make_iban(fuzz_reader *input, bank_payreq_request *request) {
    uint8_t choice = payreq_fuzz_byte(input) % 16u;
    const char *iban = ibans[choice < 10u ? choice % 4u : choice % IBANS];
    size_t length = strlen(iban);
    memcpy(request->iban, iban, length);
    request->iban_len = (uint8_t)length;
    if (payreq_fuzz_byte(input) % 8u == 7u) request->iban_len = payreq_fuzz_byte(input);
    if (payreq_fuzz_byte(input) % 8u == 7u) request->iban[BANK_IBAN_MAX - 1u] = 'Z';
}

static void make_invoices(fuzz_reader *input, bank_payreq_request *request) {
    uint8_t count = payreq_fuzz_byte(input) % (BANK_INVOICES_MAX + 2u);
    request->invoice_count = count;
    for (uint32_t index = 0; index < count && index < BANK_INVOICES_MAX; index++) {
        request->invoices[index] = fuzz_invoice_id(input);
    }
}

void fuzz_make_ask(fuzz_reader *input, int64_t time_us, fuzz_ask *ask) {
    bank_payreq_request *request = &ask->request;
    memset(ask, 0, sizeof *ask);
    int32_t amount = payreq_fuzz_byte(input) % 4u == 3u ? (int32_t)payreq_fuzz_cents(input) : (int32_t)(fuzz_u32(input) % 99999u) + 1;
    *request = payreq_bench_request(amount, payreq_fuzz_day(input, time_us), "");
    make_iban(input, request);
    make_invoices(input, request);
    make_call(input, &request->call);
    ask->tail_bytes = fuzz_text(input, ask->text);
    request->reason_len = (uint16_t)ask->tail_bytes;
    if (payreq_fuzz_byte(input) % 8u == 7u) request->reason_len = (uint16_t)(payreq_fuzz_byte(input) % (BANK_REASON_MAX + 2u));
    if (payreq_fuzz_byte(input) % 8u == 7u) request->call.ticket.person = 0;
    if (payreq_fuzz_byte(input) % 8u == 7u) request->reserved[payreq_fuzz_byte(input) % 2u] = 1;
}

bank_payreq_mark_paid fuzz_mark(fuzz_reader *input, int64_t time_us) {
    bank_payreq_mark_paid paid = {.call = payreq_bench_call(), .request = fuzz_request_id(input)};
    paid.paid_day = payreq_fuzz_day(input, time_us);
    make_call(input, &paid.call);
    if (payreq_fuzz_byte(input) % 8u == 7u) paid.call.ticket.person = 0;
    return paid;
}

bank_payreq_cancel fuzz_cancel(fuzz_reader *input) {
    bank_payreq_cancel cancel = {.call = payreq_bench_call(), .request = fuzz_request_id(input)};
    make_call(input, &cancel.call);
    if (payreq_fuzz_byte(input) % 8u == 7u) cancel.call.ticket.person = 0;
    if (payreq_fuzz_byte(input) % 8u == 7u) cancel.reserved = fuzz_u32(input);
    return cancel;
}
