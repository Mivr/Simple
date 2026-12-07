#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/rules/tests/rules_world.h"

static bankbook_state book_state;
static recon_state matches_state;
static money_ledger_shared_ledger ledger;
static money_invoices_slice invoices;
static money_bank_bank bank;
static recon_draft draft;
static recon_closed closed;
static rules_inputs inputs = {.book = &book_state.book, .matches = &matches_state.matches, .ledger = &ledger,
                              .invoices = &invoices, .bank = &bank, .draft = NULL};

void rules_world_reset(void) {
    memset(&book_state, 0, sizeof book_state);
    memset(&matches_state, 0, sizeof matches_state);
    memset(&ledger, 0, sizeof ledger);
    memset(&invoices, 0, sizeof invoices);
    memset(&bank, 0, sizeof bank);
    memset(&draft, 0, sizeof draft);
    memset(&closed, 0, sizeof closed);
    inputs.draft = NULL;
}

const rules_inputs *world_inputs(void) {
    return &inputs;
}

void world_use_draft(bool used) {
    inputs.draft = used ? &draft : NULL;
}

bankbook_book *rules_world_book(void) {
    return &book_state.book;
}

recon_matches *world_matches(void) {
    return &matches_state.matches;
}

money_ledger_shared_ledger *world_ledger(void) {
    return &ledger;
}

money_invoices_slice *world_invoices(void) {
    return &invoices;
}

money_bank_bank *world_bank(void) {
    return &bank;
}

recon_draft *world_draft(void) {
    return &draft;
}

recon_closed *rules_world_closed(void) {
    return &closed;
}

int32_t rules_world_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

uint8_t rules_world_account(const char *label, uint8_t kind, uint16_t currency) {
    books_bankbook_account_set *account;
    size_t length = strlen(label);
    if (book_state.book.n_accounts >= BOOKS_ACCOUNTS_MAX || length > BOOKS_LABEL_MAX) return 0;
    account = &book_state.book.accounts[book_state.book.n_accounts++];
    memset(account, 0, sizeof *account);
    account->account = (uint8_t)book_state.book.n_accounts;
    account->kind = kind;
    account->currency = currency;
    account->opened_day = rules_world_day("2025-01-01");
    account->label_len = (uint8_t)length;
    memcpy(account->label, label, length);
    return account->account;
}

uint32_t rules_world_line(uint8_t account, const char *day, int64_t cents, uint8_t kind) {
    bankbook_line *held;
    if (book_state.book.n_lines >= BOOKS_LINES_MAX) return 0;
    held = &book_state.book.lines[book_state.book.n_lines++];
    memset(held, 0, sizeof *held);
    held->line.line = book_state.book.n_lines;
    held->line.statement = account;
    held->line.account = account;
    held->line.kind = kind;
    held->line.booked_day = rules_world_day(day);
    held->line.amount_cents = cents;
    held->line.balance_cents = BANKBOOK_NO_BALANCE;
    held->line.rows = 1;
    held->line.seq = (uint16_t)held->line.line;
    held->line.bank_ref[0] = (uint8_t)held->line.line;
    return held->line.line;
}

static bool world_put_text(bankbook_line *held, uint32_t place, const char *text, uint8_t *length) {
    size_t bytes = text == NULL ? 0 : strlen(text);
    bankbook_book *book = &book_state.book;
    if (bytes == 0) return true;
    if (bytes > UINT8_MAX || book->pool_used + bytes > BANKBOOK_POOL_BYTES) return false;
    memcpy(book->pool + book->pool_used, text, bytes);
    held->text_at[place] = book->pool_used;
    book->pool_used += (uint32_t)bytes;
    *length = (uint8_t)bytes;
    return true;
}

bool world_line_texts(uint32_t line, const char *name, const char *reference, const char *party) {
    bankbook_line *held;
    if (line == 0 || line > book_state.book.n_lines) return false;
    held = &book_state.book.lines[line - 1u];
    if (!world_put_text(held, 0, name, &held->line.name_len)) return false;
    if (!world_put_text(held, 1, reference, &held->line.reference_len)) return false;
    return world_put_text(held, 2, party, &held->line.party_account_len);
}

bool world_card_night(uint32_t line, const char *night, uint16_t rows) {
    if (line == 0 || line > book_state.book.n_lines) return false;
    book_state.book.lines[line - 1u].line.flags = BOOKS_LINE_AGGREGATE;
    book_state.book.lines[line - 1u].line.value_day = rules_world_day(night);
    book_state.book.lines[line - 1u].line.rows = rows;
    return true;
}

bool rules_world_void_line(uint32_t line) {
    if (line == 0 || line > book_state.book.n_lines) return false;
    book_state.book.lines[line - 1u].line.void_reason = BOOKS_VOID_DUPLICATE;
    return true;
}

uint32_t rules_world_cash(const char *night, int32_t signed_cents, uint8_t kind, uint8_t category) {
    money_ledger_shared_record *entry;
    if (ledger.n_entries >= LEDGER_SHARED_ENTRIES_CAP || signed_cents == 0 || signed_cents == INT32_MIN) return 0;
    entry = &ledger.entries[ledger.n_entries++];
    memset(entry, 0, sizeof *entry);
    entry->night = rules_world_day(night);
    entry->amount_cents = signed_cents < 0 ? -signed_cents : signed_cents;
    entry->direction = signed_cents < 0 ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN;
    entry->kind = kind;
    entry->category = category;
    entry->recorded_by = WORLD_PERSON;
    return ledger.n_entries;
}

bool rules_world_void_cash(uint32_t entry) {
    if (entry == 0 || entry > ledger.n_entries) return false;
    ledger.entries[entry - 1u].flags = (uint8_t)(ledger.entries[entry - 1u].flags | LEDGER_SHARED_FLAG_VOIDED);
    return true;
}
