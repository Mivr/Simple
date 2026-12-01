#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/tests/ctfx.h"

enum { NOON_S = 43200, DECIDED_UTC = 1700000000, CONFIDENCE = 90, FILE_BYTES = 20000, REF_MARK = 0xC7, SEED_BYTES = 4 };

static uint32_t g_seed;

static bool send_parts(uint16_t command, uint16_t fact, uint32_t owner, uint8_t field, const char *text) {
    core_str_t whole = core_str_from_cstr(text);
    size_t parts = textparts_count(whole), part;
    for (part = 0; part < parts; part++) {
        textparts_part_t piece;
        if (!textparts_make(whole, part, &piece)) return false;
        club_id_from_u32(piece.owner, owner);
        piece.field = field;
        if (!ctfx_command(command, &piece, sizeof piece, fact)) return false;
    }
    return true;
}

static uint8_t length_of(const char *text) {
    return text == NULL ? 0 : (uint8_t)strlen(text);
}

static const bankbook_slice_t *book(void) {
    return ctfx_slice(BANKBOOK_SLICE);
}

uint8_t ctfx_account(const char *label, uint16_t currency, const char *iban, const char *opened) {
    bankbook_account_t account;
    memset(&account, 0, sizeof account);
    account.kind = BANKBOOK_ACCOUNT_BANK;
    account.currency = currency;
    account.opened_day = ctfx_day(opened);
    account.label_len = length_of(label);
    memcpy(account.label, label, account.label_len);
    account.iban_len = length_of(iban);
    if (iban != NULL) memcpy(account.iban, iban, account.iban_len);
    if (!ctfx_command(BANKBOOK_PUT_ACCOUNT, &account, sizeof account, BANKBOOK_ACCOUNT_SET)) return 0;
    return (uint8_t)book()->n_accounts;
}

uint16_t ctfx_statement(uint8_t account, const char *first, const char *last, int64_t opening, int64_t closing,
                        uint32_t n_lines, uint32_t file) {
    bankbook_statement_t statement;
    memset(&statement, 0, sizeof statement);
    statement.account = account;
    statement.source = BANKBOOK_SOURCE_FILE;
    statement.from_day = ctfx_day(first);
    statement.to_day = ctfx_day(last);
    statement.opening_cents = opening;
    statement.closing_cents = closing;
    statement.n_lines = n_lines;
    statement.file = file;
    if (!ctfx_command(BANKBOOK_PUT_STATEMENT, &statement, sizeof statement, BANKBOOK_STATEMENT_SET)) return 0;
    return (uint16_t)book()->n_statements;
}

static void ref_of(uint32_t seed, uint8_t ref[BANKBOOK_REF_BYTES]) {
    size_t position;
    memset(ref, 0, BANKBOOK_REF_BYTES);
    for (position = 0; position < SEED_BYTES; position++) ref[position] = (uint8_t)(seed >> (8u * position));
    ref[BANKBOOK_REF_BYTES - 1u] = REF_MARK;
}

static bankbook_line_t line_of(uint16_t statement, const char *booked, int64_t amount_cents, uint8_t kind) {
    const bankbook_statement_t *held = bankbook_statement(book(), statement);
    bankbook_line_t line;
    memset(&line, 0, sizeof line);
    line.statement = statement;
    line.account = held == NULL ? 0 : held->account;
    line.kind = kind;
    line.booked_day = ctfx_day(booked);
    line.amount_cents = amount_cents;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    ref_of(++g_seed, line.bank_ref);
    line.rows = 1;
    line.seq = (uint16_t)(g_seed % 65535u + 1u);
    return line;
}

static bool line_text(uint32_t line, uint8_t field, const char *text) {
    return text == NULL || send_parts(BANKBOOK_PUT_TEXT, BANKBOOK_TEXT_SET, line, field, text);
}

static uint32_t put_line(bankbook_line_t *line, const char *name, const char *reference, const char *party) {
    uint32_t made;
    line->name_len = length_of(name);
    line->reference_len = length_of(reference);
    line->party_account_len = length_of(party);
    if (!ctfx_command(BANKBOOK_PUT_LINE, line, sizeof *line, BANKBOOK_LINE_SET)) return 0;
    made = book()->n_lines;
    if (!line_text(made, BANKBOOK_TEXT_NAME, name) || !line_text(made, BANKBOOK_TEXT_REFERENCE, reference)) return 0;
    return line_text(made, BANKBOOK_TEXT_PARTY_ACCOUNT, party) ? made : 0;
}

uint32_t ctfx_line(uint16_t statement, const char *booked, int64_t amount_cents, uint8_t kind, const char *name,
                   const char *reference) {
    bankbook_line_t line = line_of(statement, booked, amount_cents, kind);
    return put_line(&line, name, reference, NULL);
}

uint32_t ctfx_ref_line(uint16_t statement, const char *booked, int64_t amount_cents, const char *bank_ref,
                       const char *name, const char *reference, const char *party) {
    bankbook_line_t line = line_of(statement, booked, amount_cents, BANKBOOK_KIND_TRANSFER_OUT);
    if (!bankbook_ref_from_text(core_str_from_cstr(bank_ref), line.bank_ref)) return 0;
    return put_line(&line, name, reference, party);
}

uint32_t ctfx_file(const char *path, const char *drive_id) {
    const invoices_slice_t *invoices = ctfx_slice(INVOICES_SLICE);
    invoices_file_t file;
    uint32_t made, position;
    memset(&file, 0, sizeof file);
    made = invoices->n_records + 1u;
    file.size = FILE_BYTES + made;
    file.seen_utc = DECIDED_UTC;
    file.modified_utc = DECIDED_UTC - 3600;
    for (position = 0; position < INVOICES_CHECKSUM_BYTES; position++) {
        file.checksum[position] = (uint8_t)((made >> (8u * (position % SEED_BYTES))) ^ (0x3Bu + position));
    }
    file.mime = INVOICES_MIME_PDF;
    file.path_len = length_of(path);
    file.drive_id_len = length_of(drive_id);
    if (!ctfx_command(INVOICES_ADD_FILE, &file, sizeof file, INVOICES_FILE_ADDED)) return 0;
    if (path != NULL && !send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, made, INVOICES_FIELD_PATH, path)) return 0;
    if (drive_id != NULL &&
        !send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, made, INVOICES_FIELD_DRIVE_ID, drive_id)) {
        return 0;
    }
    return made;
}

void ctfx_numbered(char *text, size_t size, const char *prefix, uint32_t number) {
    char digits[12];
    size_t count = 0, used = strlen(prefix);
    memcpy(text, prefix, used);
    do {
        digits[count++] = (char)('0' + number % 10u);
        number /= 10u;
    } while (number != 0 && count < sizeof digits);
    while (count > 0 && used + 1u < size) text[used++] = digits[--count];
    text[used] = 0;
}

uint32_t ctfx_files_until(uint32_t last) {
    const invoices_slice_t *invoices = ctfx_slice(INVOICES_SLICE);
    invoices_reading_t reading;
    char path[32], drive[32];
    while (invoices->n_records < last) {
        uint32_t made;
        ctfx_numbered(path, sizeof path, "scans/scan-", invoices->n_records + 1u);
        ctfx_numbered(drive, sizeof drive, "drive-", invoices->n_records + 1u);
        made = ctfx_file(path, drive);
        if (made == 0) return invoices->n_records;
        memset(&reading, 0, sizeof reading);
        reading.invoice = made;
        reading.outcome = INVOICES_NOT_INVOICE;
        reading.note_len = length_of("menu photo");
        if (!ctfx_command(INVOICES_PUT_READING, &reading, sizeof reading, INVOICES_READING_SET)) return 0;
        if (!send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, made, INVOICES_FIELD_READER_NOTE, "menu photo")) return 0;
    }
    return invoices->n_records;
}

static invoices_reading_t reading_of(uint32_t invoice, const ctfx_invoice_t *spec) {
    invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice;
    reading.issued_day = ctfx_day(spec->issued);
    reading.tax_day = spec->tax_day == NULL ? 0 : ctfx_day(spec->tax_day);
    reading.due_day = reading.issued_day + 14;
    reading.net_cents = spec->net_cents;
    reading.gross_cents = spec->gross_cents;
    reading.vat_cents = spec->gross_cents - spec->net_cents;
    reading.currency = spec->currency;
    reading.outcome = INVOICES_READ;
    reading.kind = spec->kind;
    reading.method = INVOICES_METHOD_CASH;
    reading.supplier_len = length_of(spec->supplier);
    reading.number_len = length_of(spec->number);
    reading.codes = spec->eik == NULL ? 0 : (uint16_t)(1u << (INVOICES_FIELD_EIK - 1u));
    memset(reading.confidence, CONFIDENCE, sizeof reading.confidence);
    return reading;
}

static bool invoice_texts(uint32_t invoice, const ctfx_invoice_t *spec) {
    if (spec->supplier != NULL &&
        !send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, invoice, INVOICES_FIELD_SUPPLIER, spec->supplier)) {
        return false;
    }
    if (spec->number != NULL &&
        !send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, invoice, INVOICES_FIELD_NUMBER, spec->number)) {
        return false;
    }
    return spec->eik == NULL ||
           send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, invoice, INVOICES_FIELD_EIK, spec->eik);
}

uint32_t ctfx_invoice(const ctfx_invoice_t *spec) {
    uint32_t made = ctfx_file("scans/invoice.pdf", "drive-invoice");
    invoices_reading_t reading = reading_of(made, spec);
    if (made == 0 || !ctfx_command(INVOICES_PUT_READING, &reading, sizeof reading, INVOICES_READING_SET)) return 0;
    return invoice_texts(made, spec) ? made : 0;
}

static uint32_t matches(void) {
    const recon_slice_t *recon = ctfx_slice(RECON_SLICE);
    return recon == NULL ? 0 : recon->n_matches;
}

static uint32_t add_member(const recon_member_t *member) {
    if (!ctfx_command(RECON_ADD_MEMBER, member, sizeof *member, RECON_MEMBER_ADDED)) return 0;
    return member->match == 0 ? matches() : member->match;
}

uint32_t ctfx_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount_cents) {
    recon_member_t member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = kind;
    member.ref = ref;
    member.person = CTFX_ANA;
    member.amount_cents = amount_cents;
    member.decided_utc = DECIDED_UTC;
    return add_member(&member);
}

uint32_t ctfx_reason(uint32_t match, uint8_t reason, uint8_t undocumented, int64_t amount_cents) {
    recon_member_t member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = RECON_REASON;
    member.reason = reason;
    member.undocumented = undocumented;
    member.person = CTFX_ANA;
    member.amount_cents = amount_cents;
    member.decided_utc = DECIDED_UTC;
    return add_member(&member);
}

uint32_t ctfx_settle_line(uint32_t line, uint8_t reason, uint8_t undocumented) {
    int64_t euro = 0;
    uint32_t match;
    if (!bankbook_line_euro(book(), line, &euro)) return 0;
    match = ctfx_member(0, RECON_LINE, line, euro);
    if (match == 0 || ctfx_reason(match, reason, undocumented, -euro) == 0) return 0;
    return match;
}

uint32_t ctfx_settle_cash(uint32_t entry, uint8_t reason, uint8_t undocumented) {
    const ledger_record_t *record = ledger_entry(ctfx_slice(LEDGER_SLICE), entry);
    int64_t signed_cents;
    uint32_t match;
    if (record == NULL) return 0;
    signed_cents = record->direction == LEDGER_OUT ? -(int64_t)record->amount_cents : record->amount_cents;
    match = ctfx_member(0, RECON_CASH, entry, signed_cents);
    if (match == 0 || ctfx_reason(match, reason, undocumented, -signed_cents) == 0) return 0;
    return match;
}

uint32_t ctfx_settle_shift_pay(uint32_t entry, const char *night, uint32_t payee) {
    const ledger_record_t *record = ledger_entry(ctfx_slice(LEDGER_SLICE), entry);
    recon_member_t member;
    uint32_t match;
    if (record == NULL || record->direction != LEDGER_OUT) return 0;
    match = ctfx_member(0, RECON_CASH, entry, -(int64_t)record->amount_cents);
    if (match == 0) return 0;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = RECON_REASON;
    member.reason = RECON_REASON_UNDOCUMENTED;
    member.undocumented = RECON_UNDOCUMENTED_SHIFT_PAY;
    member.night = ctfx_day(night);
    member.payee = payee;
    member.person = CTFX_ANA;
    member.amount_cents = record->amount_cents;
    member.decided_utc = DECIDED_UTC;
    return add_member(&member) == 0 ? 0 : match;
}

uint32_t ctfx_pay_invoice(uint32_t line, uint32_t invoice) {
    int64_t euro = 0;
    uint32_t match;
    if (!bankbook_line_euro(book(), line, &euro)) return 0;
    match = ctfx_member(0, RECON_LINE, line, euro);
    if (match == 0 || ctfx_member(match, RECON_INVOICE, invoice, -euro) == 0) return 0;
    return match;
}

uint32_t ctfx_cash(const char *night, int32_t cents, uint8_t direction, uint8_t kind, uint8_t category,
                   const char *counterparty) {
    const ledger_slice_t *ledger = ctfx_slice(LEDGER_SLICE);
    ledger_entry_t entry;
    size_t length = counterparty == NULL ? 0 : strlen(counterparty);
    memset(&entry, 0, sizeof entry);
    entry.entry = ledger->n_entries + 1u;
    entry.night = ctfx_day(night);
    entry.amount_cents = cents;
    entry.recorded_by = CTFX_BORIS;
    entry.recorded_utc = eutime_local_to_utc(entry.night, NOON_S, CLUB_UTC_OFFSET_S);
    entry.direction = direction;
    entry.kind = kind;
    entry.category = category;
    memcpy(entry.counterparty, counterparty == NULL ? "" : counterparty,
           length < LEDGER_COUNTERPARTY_MAX ? length : LEDGER_COUNTERPARTY_MAX);
    if (!ctfx_replay(LEDGER_ENTRY_ADDED, &entry, sizeof entry) || ledger->n_entries != entry.entry) return 0;
    return entry.entry;
}

bool ctfx_count(const char *night, int32_t counted_cents, int64_t book_cents) {
    const ledger_slice_t *ledger = ctfx_slice(LEDGER_SLICE);
    ledger_count_t count;
    memset(&count, 0, sizeof count);
    count.count = ledger->n_counts + 1u;
    count.night = ctfx_day(night);
    count.counted_cents = counted_cents;
    count.book_cents = book_cents;
    count.recorded_by = CTFX_BORIS;
    count.counted_utc = eutime_local_to_utc(count.night, NOON_S + 7200, CLUB_UTC_OFFSET_S);
    return ctfx_replay(LEDGER_COUNT_RECORDED, &count, sizeof count) && ledger->n_counts == count.count;
}
