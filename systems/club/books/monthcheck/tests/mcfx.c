#include "systems/club/books/monthcheck/tests/mcfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { BITS_PER_BYTE = 8, SEED_BYTES = 4, REF_MARK = 0x5C };

static const char k_iban[] = "XX00TEST0000111122223333";

int32_t mcfx_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int64_t mcfx_utc(const char *day, int32_t second_of_day) {
    return eutime_local_to_utc(mcfx_day(day), second_of_day, CLUB_UTC_OFFSET_S);
}

void mcfx_reset(mcfx_world_t *world) {
    memset(world, 0, sizeof *world);
}

monthcheck_inputs_t mcfx_inputs(const mcfx_world_t *world) {
    monthcheck_inputs_t inputs;
    inputs.monthend = &world->monthend;
    inputs.bankbook = &world->bankbook;
    inputs.recon = &world->recon;
    inputs.fiscal = &world->fiscal;
    inputs.ledger = &world->ledger;
    inputs.invoices = &world->invoices;
    inputs.invoice_texts = &world->texts;
    inputs.sales = &world->sales;
    inputs.shifts = &world->shifts;
    inputs.calendar = &world->cal;
    return inputs;
}

typedef struct {
    const ev_type_t *rows;
    const size_t *count;
    void (*fold)(void *slice, const ev_t *event);
} mcfx_route_t;

static void *slice_of(mcfx_world_t *world, uint8_t target) {
    void *slices[] = {&world->bankbook, &world->recon,  &world->fiscal, &world->monthend,
                      &world->ledger,   &world->sales,  &world->shifts, &world->cal,
                      &world->texts,    &world->notify, &world->notes};
    return target < sizeof slices / sizeof slices[0] ? slices[target] : NULL;
}

static mcfx_route_t route_of(uint8_t target) {
    static const mcfx_route_t routes[] = {
        {bankbook_types, &bankbook_n_types, bankbook_fold}, {recon_types, &recon_n_types, recon_fold},
        {fiscal_types, &fiscal_n_types, fiscal_fold},       {monthend_types, &monthend_n_types, monthend_fold},
        {ledger_types, &ledger_n_types, ledger_fold},       {sales_types, &sales_n_types, sales_fold},
        {shifts_types, &shifts_n_types, shifts_fold},       {cal_types, &cal_n_types, cal_fold},
        {invoices_types, &invoices_n_types, invoices_texts_fold},
        {notify_types, &notify_n_types, notify_fold},       {notify_types, &notify_n_types, notify_notes_fold},
    };
    mcfx_route_t none = {NULL, NULL, NULL};
    return target < sizeof routes / sizeof routes[0] ? routes[target] : none;
}

static bool make_event(uint8_t target, uint16_t type, const void *payload, size_t bytes, ev_t *out) {
    mcfx_route_t route = route_of(target);
    size_t row;
    memset(out, 0, sizeof *out);
    if (route.rows == NULL) return false;
    for (row = 0; row < *route.count; row++) {
        if (route.rows[row].id == type) return ev_put(out, &route.rows[row], payload, bytes);
    }
    return false;
}

bool mcfx_apply(mcfx_world_t *world, uint8_t target, uint16_t type, const void *payload, size_t bytes) {
    mcfx_logged_t *logged;
    if (world->n_log >= MCFX_LOG_CAP) return false;
    logged = &world->log[world->n_log];
    memset(logged, 0, sizeof *logged);
    logged->target = target;
    if (!make_event(target, type, payload, bytes, &logged->event)) return false;
    route_of(target).fold(slice_of(world, target), &logged->event);
    world->n_log++;
    return true;
}

void mcfx_replay(const mcfx_world_t *source, mcfx_world_t *target) {
    uint32_t index;
    mcfx_reset(target);
    target->invoices = source->invoices;
    for (index = 0; index < source->n_log; index++) {
        const mcfx_logged_t *logged = &source->log[index];
        route_of(logged->target).fold(slice_of(target, logged->target), &logged->event);
        target->log[index] = *logged;
    }
    target->n_log = source->n_log;
}

uint8_t mcfx_account(mcfx_world_t *world, const char *label, uint16_t currency, const char *opened,
                     const char *closed) {
    bankbook_account_t account;
    memset(&account, 0, sizeof account);
    account.account = (uint8_t)(world->bankbook.n_accounts + 1u);
    account.kind = BANKBOOK_ACCOUNT_BANK;
    account.currency = currency;
    account.opened_day = mcfx_day(opened);
    account.closed_day = closed == NULL ? 0 : mcfx_day(closed);
    account.iban_len = (uint8_t)strlen(k_iban);
    memcpy(account.iban, k_iban, strlen(k_iban));
    account.label_len = (uint8_t)strlen(label);
    memcpy(account.label, label, strlen(label));
    if (!mcfx_apply(world, MCFX_TO_BANKBOOK, BANKBOOK_ACCOUNT_SET, &account, sizeof account)) return 0;
    return world->bankbook.n_accounts == account.account ? account.account : 0;
}

uint16_t mcfx_statement(mcfx_world_t *world, uint8_t account, const char *from_day, const char *to_day, int64_t opening,
                        int64_t closing, uint32_t lines, uint32_t file) {
    bankbook_statement_t statement;
    memset(&statement, 0, sizeof statement);
    statement.statement = (uint16_t)(world->bankbook.n_statements + 1u);
    statement.account = account;
    statement.source = BANKBOOK_SOURCE_FILE;
    statement.from_day = mcfx_day(from_day);
    statement.to_day = mcfx_day(to_day);
    statement.file = file;
    statement.opening_cents = opening;
    statement.closing_cents = closing;
    statement.n_lines = lines;
    if (!mcfx_apply(world, MCFX_TO_BANKBOOK, BANKBOOK_STATEMENT_SET, &statement, sizeof statement)) return 0;
    return world->bankbook.n_statements == statement.statement ? statement.statement : 0;
}

uint32_t mcfx_line(mcfx_world_t *world, uint8_t account, uint16_t statement, const char *day, int64_t amount) {
    bankbook_line_t line;
    uint32_t next = world->bankbook.n_lines + 1u;
    size_t position;
    memset(&line, 0, sizeof line);
    line.line = next;
    line.statement = statement;
    line.account = account;
    line.kind = amount > 0 ? BANKBOOK_KIND_TRANSFER_IN : BANKBOOK_KIND_TRANSFER_OUT;
    line.booked_day = mcfx_day(day);
    line.value_day = line.booked_day;
    line.amount_cents = amount;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    for (position = 0; position < SEED_BYTES; position++) {
        line.bank_ref[position] = (uint8_t)(next >> (BITS_PER_BYTE * position));
    }
    line.bank_ref[BANKBOOK_REF_BYTES - 1u] = REF_MARK;
    line.rows = 1;
    line.seq = (uint16_t)next;
    if (!mcfx_apply(world, MCFX_TO_BANKBOOK, BANKBOOK_LINE_SET, &line, sizeof line)) return 0;
    return world->bankbook.n_lines == next ? next : 0;
}

uint32_t mcfx_cash(mcfx_world_t *world, const char *night, uint8_t direction, int32_t amount) {
    ledger_entry_t entry;
    memset(&entry, 0, sizeof entry);
    entry.entry = world->ledger.n_entries + 1u;
    entry.night = mcfx_day(night);
    entry.amount_cents = amount;
    entry.recorded_by = MCFX_PERSON;
    entry.recorded_utc = mcfx_utc(night, MCFX_NOON + 3600);
    entry.direction = direction;
    entry.kind = direction == LEDGER_IN ? LEDGER_KIND_INCOME : LEDGER_KIND_EXPENSE;
    entry.category = ledger_default_category(entry.kind);
    entry.till = direction == LEDGER_IN ? LEDGER_TILL_BAR : LEDGER_TILL_NONE;
    if (!mcfx_apply(world, MCFX_TO_LEDGER, LEDGER_ENTRY_ADDED, &entry, sizeof entry)) return 0;
    return world->ledger.n_entries == entry.entry ? entry.entry : 0;
}

bool mcfx_count(mcfx_world_t *world, const char *night) {
    ledger_count_t count;
    memset(&count, 0, sizeof count);
    count.count = world->ledger.n_counts + 1u;
    count.night = mcfx_day(night);
    count.counted_cents = 50000;
    count.recorded_by = MCFX_PERSON;
    count.counted_utc = mcfx_utc(night, MCFX_NOON + 7200);
    if (!mcfx_apply(world, MCFX_TO_LEDGER, LEDGER_COUNT_RECORDED, &count, sizeof count)) return false;
    return world->ledger.n_counts == count.count;
}

uint32_t mcfx_invoice(mcfx_world_t *world, uint8_t state, uint8_t kind, int32_t gross, uint16_t currency,
                      const char *tax_day, const char *seen_day) {
    invoices_record_t *record;
    if (world->invoices.n_records >= INVOICES_CAP) return 0;
    record = &world->invoices.records[world->invoices.n_records];
    memset(record, 0, sizeof *record);
    record->reader_state = state;
    record->kind = kind;
    record->gross_cents = gross;
    record->currency = currency;
    record->method = INVOICES_METHOD_CASH;
    record->issued_day = tax_day == NULL ? mcfx_day(seen_day) : mcfx_day(tax_day);
    record->tax_day = tax_day == NULL ? 0 : mcfx_day(tax_day);
    record->seen_utc = mcfx_utc(seen_day, MCFX_NOON);
    memcpy(record->eik, "123456789", sizeof "123456789" - 1u);
    world->invoices.n_records++;
    return world->invoices.n_records;
}

static bool put_text(mcfx_world_t *world, uint32_t invoice, uint8_t field, const char *text) {
    textparts_part_t part;
    memset(&part, 0, sizeof part);
    if (!textparts_make(core_str_from_cstr(text), 0, &part)) return false;
    club_id_from_u32(part.owner, invoice);
    part.field = field;
    return mcfx_apply(world, MCFX_TO_TEXTS, INVOICES_TEXT_SET, &part, sizeof part);
}

bool mcfx_invoice_texts(mcfx_world_t *world, uint32_t invoice) {
    static const char supplier[] = "Invented Drinks Ltd";
    static const char number[] = "0000004711";
    invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice;
    reading.supplier_len = (uint8_t)(sizeof supplier - 1u);
    reading.number_len = (uint8_t)(sizeof number - 1u);
    if (!mcfx_apply(world, MCFX_TO_TEXTS, INVOICES_READING_SET, &reading, sizeof reading)) return false;
    return put_text(world, invoice, INVOICES_FIELD_SUPPLIER, supplier) &&
           put_text(world, invoice, INVOICES_FIELD_NUMBER, number);
}
