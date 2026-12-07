#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/tests/recon_world.h"

typedef struct world_bank_line {
    int64_t amount_cents;
    int32_t booked_day;
    uint16_t currency;
    uint8_t voided;
    uint8_t reserved;
} world_bank_line;

static recon_state book_state;
static money_ledger_shared_ledger ledger;
static money_invoices_slice invoices;
static money_bank_bank bank;
static recon_closed closed;
static world_bank_line lines[WORLD_LINES];
static uint32_t line_count;
static recon_reads reads = {.book = &book_state.matches, .ledger = &ledger, .invoices = &invoices, .bank = &bank,
                            .closed = &closed};

static const uint16_t account_currency[] = {0, WORLD_EUR, WORLD_BGN, WORLD_USD, WORLD_EUR};

recon_matches *world_book(void) {
    return &book_state.matches;
}

const recon_reads *world_reads(void) {
    return &reads;
}

money_invoices_slice *recon_world_invoices(void) {
    return &invoices;
}

recon_closed *world_closed(void) {
    return &closed;
}

int32_t recon_world_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

void world_setup(void) {
    memset(&book_state, 0, sizeof book_state);
    memset(&ledger, 0, sizeof ledger);
    memset(&invoices, 0, sizeof invoices);
    memset(&bank, 0, sizeof bank);
    memset(&closed, 0, sizeof closed);
    memset(lines, 0, sizeof lines);
    line_count = 0;
    world_log_stop();
}

uint32_t world_line(uint8_t account, const char *day, int64_t amount) {
    world_bank_line *line;
    if (line_count >= WORLD_LINES || account == 0 || account > WORLD_WALLET) return 0;
    line = &lines[line_count++];
    line->amount_cents = amount;
    line->booked_day = recon_world_day(day);
    line->currency = account_currency[account];
    return line_count;
}

bool world_void_line(uint32_t line) {
    if (line == 0 || line > line_count) return false;
    lines[line - 1u].voided = 1;
    return true;
}

uint32_t world_lines(void) {
    return line_count;
}

recon_line world_line_facts(uint32_t line) {
    recon_line facts;
    int64_t euro = 0;
    memset(&facts, 0, sizeof facts);
    if (line == 0 || line > line_count) return facts;
    facts.line = line;
    facts.known = 1;
    facts.booked_day = lines[line - 1u].booked_day;
    facts.voided = lines[line - 1u].voided;
    facts.has_euro = euro_from_cents(lines[line - 1u].amount_cents, lines[line - 1u].currency, &euro) ? 1 : 0;
    facts.euro_cents = euro;
    return facts;
}

static uint32_t add_entry(const char *night, uint8_t direction, uint8_t kind, int32_t amount) {
    money_ledger_shared_record *entry;
    if (ledger.n_entries >= LEDGER_SHARED_ENTRIES_CAP) return 0;
    entry = &ledger.entries[ledger.n_entries];
    memset(entry, 0, sizeof *entry);
    entry->night = recon_world_day(night);
    entry->amount_cents = amount;
    entry->recorded_by = WORLD_PERSON;
    entry->direction = direction;
    entry->kind = kind;
    ledger.n_entries++;
    return ledger.n_entries;
}

uint32_t world_cash(const char *night, uint8_t direction, int32_t amount) {
    uint8_t kind = direction == LEDGER_SHARED_IN ? LEDGER_SHARED_KIND_INCOME : LEDGER_SHARED_KIND_EXPENSE;
    return add_entry(night, direction, kind, amount);
}

uint32_t world_correction(const char *night, uint8_t direction, int32_t amount) {
    return add_entry(night, direction, LEDGER_SHARED_KIND_CORRECTION, amount);
}

void world_void_cash(uint32_t entry) {
    if (entry == 0 || entry > ledger.n_entries) return;
    ledger.entries[entry - 1u].flags = (uint8_t)(ledger.entries[entry - 1u].flags | LEDGER_SHARED_FLAG_VOIDED);
}

uint32_t world_invoice(uint8_t kind, int32_t gross, uint16_t currency) {
    money_invoices_record *record;
    if (invoices.n_records >= MONEY_INVOICES_CAP) return 0;
    record = &invoices.records[invoices.n_records];
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->kind = kind;
    record->gross_cents = gross;
    record->currency = currency;
    invoices.n_records++;
    return invoices.n_records;
}

uint32_t recon_world_request(int32_t amount, uint8_t status) {
    money_bank_request *record;
    if (bank.n_requests >= MONEY_BANK_REQUESTS_CAP) return 0;
    record = &bank.request[bank.n_requests];
    memset(record, 0, sizeof *record);
    record->request = bank.n_requests + 1u;
    record->requested_by = WORLD_PERSON;
    record->amount_cents = amount;
    record->status = status;
    bank.n_requests++;
    return bank.n_requests;
}

void world_link(uint32_t invoice, uint32_t request) {
    if (invoice == 0 || invoice > invoices.n_records) return;
    invoices.records[invoice - 1u].paid_by = INVOICES_PAID_BY_REQUEST;
    invoices.records[invoice - 1u].paid_ref = request;
}

bool recon_world_close_month(const char *month_first) {
    return recon_closed_add(&closed, recon_world_day(month_first));
}

bool world_reopen_month(const char *month_first) {
    int32_t month = recon_world_day(month_first);
    for (uint32_t position = 0; position < closed.count; position++) {
        if (closed.month_day[position] != month) continue;
        closed.month_day[position] = closed.month_day[closed.count - 1u];
        closed.count--;
        return true;
    }
    return false;
}
