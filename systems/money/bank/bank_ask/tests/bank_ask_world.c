#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"

enum { DAY_SECONDS = 86400, HOUR_SECONDS = 3600, MINUTE_SECONDS = 60, MICROSECONDS = 1000000 };

const char bench_ice_id[] = "3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d";
const char bench_ice_iban[] = "BG95EXMP12341012345678";
const char bench_sound_id[] = "9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f";
const char bench_sound_iban[] = "BG73TEST56781098765432";
const char bench_other_iban[] = "BG15XMPL98765432109876";

static money_bank_bank world_bank;
static money_invoices_slice world_invoices;
static money_ledger_shared_ledger world_ledger;
static wallet_book world_wallet;
static int64_t now_us;
static _Alignas(16) unsigned char direct_scratch_area[sizeof(bank_ask_scratch)];

money_bank_bank *bank_ask_bench_bank(void) {
    return &world_bank;
}

money_invoices_slice *bank_ask_bench_invoices(void) {
    return &world_invoices;
}

money_ledger_shared_ledger *bank_ask_bench_ledger(void) {
    return &world_ledger;
}

wallet_book *bench_wallet(void) {
    return &world_wallet;
}

void bench_set_now(int64_t time_us) {
    now_us = time_us;
}

int64_t bank_ask_bench_now(void) {
    return now_us;
}

int32_t bank_ask_bench_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t bench_local_us(const char *date, int32_t hour, int32_t minute) {
    int32_t second = hour * HOUR_SECONDS + minute * MINUTE_SECONDS;
    return eutime_local_to_utc(bank_ask_bench_day(date), second, BANK_ASK_UTC_OFFSET_S) * MICROSECONDS;
}

bool bank_ask_bench_account(const char *account_id, uint8_t account[BANK_ID_BYTES]) {
    return wallet_id_from_text(core_str_from_cstr(account_id), account);
}

bool bank_ask_bench_payee(const char *account_id, const char *iban, uint8_t flags) {
    wallet_payee *payee = &world_wallet.payees[world_wallet.n_payees];
    size_t length = strlen(iban);
    if (world_wallet.n_payees >= WALLET_PAYEES_CAP || length > BANK_IBAN_MAX) return false;
    memset(payee, 0, sizeof *payee);
    if (!bank_ask_bench_account(account_id, payee->account)) return false;
    memcpy(payee->iban, iban, length);
    payee->iban_len = (uint8_t)length;
    payee->flags = flags;
    world_wallet.n_payees++;
    return true;
}

static uint16_t bench_iban_entry(const char *iban) {
    size_t length = iban == NULL ? 0 : strlen(iban);
    money_invoices_iban *entry = &world_invoices.ibans[world_invoices.n_ibans];
    if (length == 0 || length > INVOICES_IBAN_MAX || world_invoices.n_ibans >= MONEY_INVOICES_IBANS_CAP) return 0;
    memset(entry, 0, sizeof *entry);
    memcpy(entry->iban, iban, length);
    entry->length = (uint8_t)length;
    world_invoices.n_ibans++;
    return (uint16_t)world_invoices.n_ibans;
}

void bench_invoice_of(uint32_t invoice, const char *iban, uint8_t kind, uint8_t flags) {
    money_invoices_record *record = &world_invoices.records[invoice - 1u];
    if (world_invoices.n_records < invoice) world_invoices.n_records = invoice;
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->kind = kind;
    record->flags = flags;
    record->gross_cents = BENCH_HUNDRED;
    record->currency = MONEY_INVOICES_CURRENCY_EUR;
    record->iban = bench_iban_entry(iban);
}

void bank_ask_bench_invoice(uint32_t invoice, const char *iban) {
    bench_invoice_of(invoice, iban, INVOICES_KIND_INVOICE, 0);
}

void bench_unread(uint32_t invoice) {
    money_invoices_record *record = &world_invoices.records[invoice - 1u];
    if (world_invoices.n_records < invoice) world_invoices.n_records = invoice;
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_NEW;
}

void bank_ask_bench_link(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    world_invoices.records[invoice - 1u].paid_by = paid_by;
    world_invoices.records[invoice - 1u].paid_ref = reference;
}

void bank_ask_bench_entry(uint32_t entry, bool voided) {
    if (world_ledger.n_entries < entry) world_ledger.n_entries = entry;
    memset(&world_ledger.entries[entry - 1u], 0, sizeof world_ledger.entries[0]);
    world_ledger.entries[entry - 1u].amount_cents = -BENCH_HUNDRED;
    world_ledger.entries[entry - 1u].flags = voided ? LEDGER_SHARED_FLAG_VOIDED : 0;
}

void bank_ask_bench_request(uint32_t request, uint8_t status, int32_t paid_day) {
    money_bank_request *record = &world_bank.request[request - 1u];
    if (world_bank.n_requests < request) world_bank.n_requests = request;
    memset(record, 0, sizeof *record);
    record->request = request;
    record->status = status;
    record->amount_cents = BENCH_HUNDRED;
    record->paid_day = paid_day;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    const bench_book *book = out->host;
    *bytes = book->scratch_bytes;
    if (book->scratch_bytes == 0u) return NULL;
    return direct_scratch_area;
}

void bank_ask_bench_direct(const bench_scene *scene, const call_request *call, bench_book *book) {
    const ev_view_read reads[4] = {{.state = &world_bank, .bytes = sizeof world_bank},
                                   {.state = &world_invoices, .bytes = sizeof world_invoices},
                                   {.state = &world_ledger, .bytes = sizeof world_ledger},
                                   {.state = &world_wallet, .bytes = sizeof world_wallet}};
    ev_view view = {.reads = reads, .read_count = book->without_state ? 0u : 4u, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = BANK_CALL_ASKED, .seq = 1, .time_us = scene->time_us};
    bool without_state = book->without_state;
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    book->without_state = without_state;
    book->scratch_bytes = scene->scratch_bytes;
    bank_ask_module.handlers[0].handle(&view, &head, payload, &out);
}
