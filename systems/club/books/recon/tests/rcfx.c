#include "systems/club/books/recon/tests/rcfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { BITS_PER_BYTE = 8, SEED_BYTES = 4, REF_MARK = 0x6B, NOON_S = 43200, ACCOUNTS = 4 };

static const char k_iban[] = "XX00TEST0000444455556666";

int32_t rcfx_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

static ev_t typed_event(const ev_type_t *rows, size_t count, uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    size_t row;
    memset(&event, 0, sizeof event);
    for (row = 0; row < count; row++) {
        if (rows[row].id != type) continue;
        if (!ev_put(&event, &rows[row], payload, bytes)) memset(&event, 0xEE, sizeof event);
        return event;
    }
    memset(&event, 0xEE, sizeof event);
    return event;
}

ev_t rcfx_ev(uint16_t type, const void *payload, size_t bytes) {
    return typed_event(recon_types, recon_n_types, type, payload, bytes);
}

static bool book_command(rcfx_world_t *world, uint16_t type, const void *payload, size_t bytes, uint16_t fact) {
    const void *slices[2];
    ev_t command = typed_event(bankbook_types, bankbook_n_types, type, payload, bytes), out[1];
    rx_emit_t emit;
    slices[0] = &world->book;
    slices[1] = &world->months;
    emit.ev = out;
    emit.n = 0;
    emit.cap = 1;
    bankbook_react(slices, &command, &emit);
    if (emit.n != 1 || out[0].h.type != fact) return false;
    bankbook_fold(&world->book, &out[0]);
    return true;
}

static bool add_account(rcfx_world_t *world, const char *label, uint16_t currency, uint8_t kind) {
    bankbook_account_t account;
    memset(&account, 0, sizeof account);
    account.kind = kind;
    account.currency = currency;
    account.opened_day = rcfx_day("2026-01-01");
    account.iban_len = (uint8_t)strlen(k_iban);
    memcpy(account.iban, k_iban, strlen(k_iban));
    account.label_len = (uint8_t)strlen(label);
    memcpy(account.label, label, strlen(label));
    return book_command(world, BANKBOOK_PUT_ACCOUNT, &account, sizeof account, BANKBOOK_ACCOUNT_SET);
}

static bool add_statement(rcfx_world_t *world, uint8_t account) {
    bankbook_statement_t statement;
    memset(&statement, 0, sizeof statement);
    statement.account = account;
    statement.source = BANKBOOK_SOURCE_TYPED;
    statement.from_day = rcfx_day("2026-09-01");
    statement.to_day = rcfx_day("2027-01-31");
    return book_command(world, BANKBOOK_PUT_STATEMENT, &statement, sizeof statement, BANKBOOK_STATEMENT_SET);
}

bool rcfx_setup(rcfx_world_t *world) {
    uint8_t account;
    memset(world, 0, sizeof *world);
    if (!add_account(world, "main-bank", RCFX_EUR, BANKBOOK_ACCOUNT_BANK)) return false;
    if (!add_account(world, "leva-bank", RCFX_BGN, BANKBOOK_ACCOUNT_BANK)) return false;
    if (!add_account(world, "dollar-bank", RCFX_USD, BANKBOOK_ACCOUNT_BANK)) return false;
    if (!add_account(world, "card-wallet", RCFX_EUR, BANKBOOK_ACCOUNT_ACQUIRER_WALLET)) return false;
    for (account = 1; account <= ACCOUNTS; account++) {
        if (!add_statement(world, account)) return false;
    }
    return true;
}

static void make_ref(uint32_t seed, uint8_t ref[BANKBOOK_REF_BYTES]) {
    size_t position;
    memset(ref, 0, BANKBOOK_REF_BYTES);
    for (position = 0; position < SEED_BYTES; position++) ref[position] = (uint8_t)(seed >> (BITS_PER_BYTE * position));
    ref[BANKBOOK_REF_BYTES - 1u] = REF_MARK;
}

uint32_t rcfx_line(rcfx_world_t *world, uint8_t account, const char *day, int64_t amount) {
    bankbook_line_t line;
    uint32_t next = world->book.n_lines + 1u;
    memset(&line, 0, sizeof line);
    line.statement = account;
    line.account = account;
    line.kind = amount > 0 ? BANKBOOK_KIND_TRANSFER_IN : BANKBOOK_KIND_TRANSFER_OUT;
    line.booked_day = rcfx_day(day);
    line.amount_cents = amount;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    make_ref(next, line.bank_ref);
    line.rows = 1;
    line.seq = (uint16_t)next;
    return book_command(world, BANKBOOK_PUT_LINE, &line, sizeof line, BANKBOOK_LINE_SET) ? next : 0;
}

bool rcfx_void_line(rcfx_world_t *world, uint32_t line) {
    bankbook_void_t decision;
    memset(&decision, 0, sizeof decision);
    decision.id = line;
    decision.what = BANKBOOK_VOID_LINE;
    decision.reason = BANKBOOK_VOID_DUPLICATE;
    decision.person = RCFX_PERSON;
    decision.decided_utc = eutime_local_to_utc(rcfx_day("2026-11-03"), NOON_S, CLUB_UTC_OFFSET_S);
    return book_command(world, BANKBOOK_VOID, &decision, sizeof decision, BANKBOOK_VOIDED);
}

static uint32_t add_entry(rcfx_world_t *world, const char *night, uint8_t direction, uint8_t kind, int32_t amount) {
    ledger_record_t *entry;
    if (world->ledger.n_entries >= LEDGER_ENTRIES_CAP) return 0;
    entry = &world->ledger.entries[world->ledger.n_entries];
    memset(entry, 0, sizeof *entry);
    entry->night = rcfx_day(night);
    entry->amount_cents = amount;
    entry->recorded_by = RCFX_PERSON;
    entry->recorded_utc = eutime_local_to_utc(entry->night, NOON_S, CLUB_UTC_OFFSET_S);
    entry->direction = direction;
    entry->kind = kind;
    world->ledger.n_entries++;
    return world->ledger.n_entries;
}

uint32_t rcfx_cash(rcfx_world_t *world, const char *night, uint8_t direction, int32_t amount) {
    uint8_t kind = direction == LEDGER_IN ? LEDGER_KIND_INCOME : LEDGER_KIND_EXPENSE;
    return add_entry(world, night, direction, kind, amount);
}

uint32_t rcfx_correction(rcfx_world_t *world, const char *night, uint8_t direction, int32_t amount) {
    return add_entry(world, night, direction, LEDGER_KIND_CORRECTION, amount);
}

void rcfx_void_cash(rcfx_world_t *world, uint32_t entry) {
    if (entry == 0 || entry > world->ledger.n_entries) return;
    world->ledger.entries[entry - 1u].flags = (uint8_t)(world->ledger.entries[entry - 1u].flags | LEDGER_FLAG_VOIDED);
}

uint32_t rcfx_invoice(rcfx_world_t *world, uint8_t kind, int32_t gross, uint16_t currency) {
    invoices_record_t *record;
    if (world->invoices.n_records >= INVOICES_CAP) return 0;
    record = &world->invoices.records[world->invoices.n_records];
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->verdict = INVOICES_VERDICT_INVOICE;
    record->kind = kind;
    record->gross_cents = gross;
    record->currency = currency;
    world->invoices.n_records++;
    return world->invoices.n_records;
}

uint32_t rcfx_request(rcfx_world_t *world, int32_t amount, uint8_t status) {
    payreq_record_t *record;
    if (world->payreq.n_requests >= PAYREQ_CAP) return 0;
    record = &world->payreq.records[world->payreq.n_requests];
    memset(record, 0, sizeof *record);
    record->request = world->payreq.n_requests + 1u;
    record->requested_by = RCFX_PERSON;
    record->amount_cents = amount;
    record->status = status;
    world->payreq.n_requests++;
    return world->payreq.n_requests;
}

void rcfx_link(rcfx_world_t *world, uint32_t invoice, uint32_t request) {
    if (invoice == 0 || invoice > world->invoices.n_records) return;
    world->invoices.records[invoice - 1u].paid_by = INVOICES_PAID_BY_REQUEST;
    world->invoices.records[invoice - 1u].paid_ref = request;
}

recon_member_t rcfx_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    recon_member_t member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = kind;
    member.ref = ref;
    member.person = RCFX_PERSON;
    member.amount_cents = amount;
    member.decided_utc = eutime_local_to_utc(rcfx_day("2026-11-05"), NOON_S, CLUB_UTC_OFFSET_S);
    return member;
}

recon_member_t rcfx_reason(uint32_t match, uint8_t reason, int64_t amount) {
    recon_member_t member = rcfx_member(match, RECON_REASON, 0, amount);
    member.reason = reason;
    return member;
}

recon_dissolve_t rcfx_dissolution(uint32_t match, const char *why) {
    recon_dissolve_t decision;
    memset(&decision, 0, sizeof decision);
    decision.match = match;
    decision.person = RCFX_PERSON;
    decision.decided_utc = eutime_local_to_utc(rcfx_day("2026-11-06"), NOON_S, CLUB_UTC_OFFSET_S);
    decision.reason_len = (uint8_t)strlen(why);
    return decision;
}

textparts_part_t rcfx_part(uint32_t match, uint8_t field, const char *text, size_t part) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    if (!textparts_make(core_str_from_cstr(text), part, &made)) memset(&made, 0xEE, sizeof made);
    club_id_from_u32(made.owner, match);
    made.field = field;
    return made;
}
