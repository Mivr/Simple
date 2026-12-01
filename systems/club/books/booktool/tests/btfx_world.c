#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum {
    BITS_PER_BYTE = 8,
    SEED_BYTES = 4,
    REF_MARK = 0xB7,
    CLOSE_ON_DAY = 10,
    NOON_S = 43200,
    FILE_BYTES = 20000,
    VOIDER = 1,
    DECIDED_UTC = 1700000000
};

uint8_t btfx_account(const char *label, uint8_t kind, uint16_t currency, const char *iban, const char *opened) {
    bankbook_account_t account;
    memset(&account, 0, sizeof account);
    account.kind = kind;
    account.currency = currency;
    account.opened_day = btfx_day(opened);
    account.label_len = (uint8_t)strlen(label);
    memcpy(account.label, label, account.label_len);
    if (iban != NULL) {
        account.iban_len = (uint8_t)strlen(iban);
        memcpy(account.iban, iban, account.iban_len);
    }
    if (!btfx_command(BANKBOOK_PUT_ACCOUNT, &account, sizeof account, BANKBOOK_ACCOUNT_SET)) return 0;
    return (uint8_t)btfx_book()->n_accounts;
}

bool btfx_close_account(uint8_t account, const char *closed) {
    bankbook_account_t held = *bankbook_account(btfx_book(), account);
    held.closed_day = btfx_day(closed);
    return btfx_command(BANKBOOK_PUT_ACCOUNT, &held, sizeof held, BANKBOOK_ACCOUNT_SET);
}

uint16_t btfx_statement(uint8_t account, const char *first, const char *last, int64_t opening, int64_t closing,
                        uint32_t n_lines) {
    bankbook_statement_t statement;
    memset(&statement, 0, sizeof statement);
    statement.account = account;
    statement.source = BANKBOOK_SOURCE_TYPED;
    statement.from_day = btfx_day(first);
    statement.to_day = btfx_day(last);
    statement.opening_cents = opening;
    statement.closing_cents = closing;
    statement.n_lines = n_lines;
    if (!btfx_command(BANKBOOK_PUT_STATEMENT, &statement, sizeof statement, BANKBOOK_STATEMENT_SET)) return 0;
    return (uint16_t)btfx_book()->n_statements;
}

bool btfx_attach(uint16_t statement, uint32_t file) {
    bankbook_statement_t held = *bankbook_statement(btfx_book(), statement);
    held.file = file;
    return btfx_command(BANKBOOK_PUT_STATEMENT, &held, sizeof held, BANKBOOK_STATEMENT_SET);
}

void btfx_ref(uint32_t seed, uint8_t ref[BANKBOOK_REF_BYTES]) {
    size_t position;
    memset(ref, 0, BANKBOOK_REF_BYTES);
    for (position = 0; position < SEED_BYTES; position++) ref[position] = (uint8_t)(seed >> (BITS_PER_BYTE * position));
    ref[BANKBOOK_REF_BYTES - 1u] = REF_MARK;
}

static uint32_t put_line_on(uint16_t statement, int32_t booked_day, int64_t amount_cents, uint32_t seed) {
    const bankbook_statement_t *held = bankbook_statement(btfx_book(), statement);
    bankbook_line_t line;
    memset(&line, 0, sizeof line);
    line.statement = statement;
    line.account = held == NULL ? 0 : held->account;
    line.kind = amount_cents > 0 ? BANKBOOK_KIND_TRANSFER_IN : BANKBOOK_KIND_FEE;
    line.booked_day = booked_day;
    line.amount_cents = amount_cents;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    btfx_ref(seed, line.bank_ref);
    line.rows = 1;
    line.seq = (uint16_t)(seed & 0xFFFFu) == 0 ? 1 : (uint16_t)(seed & 0xFFFFu);
    if (!btfx_command(BANKBOOK_PUT_LINE, &line, sizeof line, BANKBOOK_LINE_SET)) return 0;
    return btfx_book()->n_lines;
}

uint32_t btfx_line(uint16_t statement, const char *booked, int64_t amount_cents, uint32_t seed) {
    return put_line_on(statement, btfx_day(booked), amount_cents, seed);
}

uint32_t btfx_lines_on(uint16_t statement, int32_t first_day, int32_t days, uint32_t count, int64_t amount_cents,
                       uint32_t first_seed) {
    uint32_t position, made = 0;
    for (position = 0; position < count; position++) {
        int32_t day = first_day + (int32_t)(position % (uint32_t)days);
        if (put_line_on(statement, day, amount_cents, first_seed + position) != 0) made++;
    }
    return made;
}

static bool add_file(uint32_t seed) {
    invoices_file_t file;
    size_t position;
    memset(&file, 0, sizeof file);
    file.size = FILE_BYTES + seed;
    file.seen_utc = DECIDED_UTC;
    file.modified_utc = DECIDED_UTC - 3600;
    for (position = 0; position < INVOICES_CHECKSUM_BYTES; position++) {
        file.checksum[position] = (uint8_t)((seed >> (BITS_PER_BYTE * (position % SEED_BYTES))) ^ (0x5Au + position));
    }
    file.mime = INVOICES_MIME_PDF;
    file.path_len = 1;
    file.drive_id_len = 1;
    return btfx_command(INVOICES_ADD_FILE, &file, sizeof file, INVOICES_FILE_ADDED);
}

uint32_t btfx_files(uint32_t count) {
    const invoices_slice_t *invoices = btfx_slice(INVOICES_SLICE);
    uint32_t next;
    for (next = invoices->n_records + 1u; next <= count; next++) {
        if (!add_file(next)) break;
    }
    return invoices->n_records;
}

bool btfx_close_month(const char *month_first) {
    monthend_close_t closing;
    int32_t month = btfx_day(month_first);
    memset(&closing, 0, sizeof closing);
    closing.month_day = month;
    closing.person = BTFX_ANA;
    closing.decided_utc = eutime_local_to_utc(eutime_month_next(month) + CLOSE_ON_DAY - 1, NOON_S, CLUB_UTC_OFFSET_S);
    return btfx_command(MONTHEND_CLOSE, &closing, sizeof closing, MONTHEND_CLOSED);
}

bool btfx_void_statement(uint16_t statement) {
    bankbook_void_t decision;
    memset(&decision, 0, sizeof decision);
    decision.id = statement;
    decision.what = BANKBOOK_VOID_STATEMENT;
    decision.reason = BANKBOOK_VOID_WRONG_IMPORT;
    decision.person = VOIDER;
    decision.decided_utc = DECIDED_UTC;
    return btfx_command(BANKBOOK_VOID, &decision, sizeof decision, BANKBOOK_VOIDED);
}
