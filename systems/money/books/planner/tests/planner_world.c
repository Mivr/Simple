#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/planner/tests/planner_world.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum { SCENE_KINDS = 8192, SCENE_REFS = 8192, SCENE_INSTANCES = 16, SCENE_STEP_BYTES = 1048576 };

static bankbook_state book_state;
static recon_state matches_state;
static monthend_state months_state;
static money_ledger_shared_state ledger_state;
static money_invoices_state invoices_state;
static money_bank_state bank_state;
static evplan plan;
static evplan_kind kinds[SCENE_KINDS];
static evplan_ref refs[SCENE_REFS];
static evplan_instance instances[SCENE_INSTANCES];
static bool opened;
static evplan_rc built = EVPLAN_ARG;
static evwire_report report;

static const ev_instance books_instances[] = {
    {.module = &planner_module},
    {.module = &bankbook_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &recon_module, .state = &matches_state, .state_bytes = sizeof matches_state},
    {.module = &monthend_module, .state = &months_state, .state_bytes = sizeof months_state},
};

static const ev_subsystem subsystems[] = {
    {.name = "money", .catalog = &money_catalog},
    {.name = "pos", .catalog = &pos_catalog},
    {.name = "bank", .catalog = &bank_catalog},
    {.name = "invoices", .catalog = &invoices_catalog},
    {.name = "books", .catalog = &books_catalog, .instances = books_instances, .instance_count = 4},
};

static const ev_instance shared[] = {
    {.module = &money_bank_module, .state = &bank_state, .state_bytes = sizeof bank_state},
    {.module = &money_invoices_module, .state = &invoices_state, .state_bytes = sizeof invoices_state},
    {.module = &money_ledger_shared_module, .state = &ledger_state, .state_bytes = sizeof ledger_state},
};

static const ev_kind_ref inputs[] = {
    {BOOKS_APPLY_SUGGESTIONS, &books_apply_suggestions_entry},
    {BOOKS_MATCH, &books_match_entry},
    {BOOKS_UNMATCH, &books_unmatch_entry},
    {BOOKS_VOID, &books_void_entry},
};

static const ev_system money = {.name = "money", .subsystems = subsystems, .subsystem_count = 5,
                                .foreign = &money_foreign, .shared = shared, .shared_count = 3, .inputs = inputs,
                                .input_count = 4, .step_bytes = SCENE_STEP_BYTES};

static const ev_system *const systems[] = {&money};

static const ev_application application = {.name = "money_planner", .systems = systems, .system_count = 1};

void scene_reset(void) {
    memset(&book_state, 0, sizeof book_state);
    memset(&matches_state, 0, sizeof matches_state);
    memset(&months_state, 0, sizeof months_state);
    memset(&ledger_state, 0, sizeof ledger_state);
    memset(&invoices_state, 0, sizeof invoices_state);
    memset(&bank_state, 0, sizeof bank_state);
    direct_time(SCENE_TIME_US);
    direct_drop_reads(false);
    direct_person(SCENE_PERSON);
}

bool scene_open(void) {
    evplan_args args = {.application = &application, .mode = EVWIRE_BENCH,
                        .tables = {kinds, SCENE_KINDS, refs, SCENE_REFS, instances, SCENE_INSTANCES}};
    if (!opened) built = evplan_build(&plan, &args, &report);
    opened = built == EVPLAN_OK;
    scene_reset();
    return opened;
}

evplan_rc scene_built(evwire_report *found) {
    *found = report;
    return built;
}

const evplan *scene_plan(void) {
    return &plan;
}

bankbook_book *scene_book(void) {
    return &book_state.book;
}

recon_matches *scene_matches(void) {
    return &matches_state.matches;
}

monthend_months *scene_months(void) {
    return &months_state.months;
}

money_ledger_shared_ledger *scene_ledger(void) {
    return &ledger_state.ledger;
}

money_invoices_slice *scene_invoices(void) {
    return &invoices_state.invoices;
}

money_bank_bank *scene_bank(void) {
    return &bank_state.bank;
}

int32_t scene_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

static void scene_statement_of(uint8_t account) {
    bankbook_book *book = scene_book();
    books_bankbook_statement_set *statement = &book->statements[book->n_statements++];
    memset(statement, 0, sizeof *statement);
    statement->statement = (uint16_t)book->n_statements;
    statement->account = account;
    statement->source = BOOKS_STATEMENT_TYPED;
    statement->from_day = scene_day("2026-09-01");
    statement->to_day = scene_day("2026-12-31");
}

uint8_t scene_account(const char *label, uint8_t kind, uint16_t currency) {
    bankbook_book *book = scene_book();
    books_bankbook_account_set *account;
    size_t length = strlen(label);
    if (book->n_accounts >= BOOKS_ACCOUNTS_MAX || length > BOOKS_LABEL_MAX) return 0;
    account = &book->accounts[book->n_accounts++];
    memset(account, 0, sizeof *account);
    account->account = (uint8_t)book->n_accounts;
    account->kind = kind;
    account->currency = currency;
    account->opened_day = scene_day("2025-01-01");
    account->label_len = (uint8_t)length;
    memcpy(account->label, label, length);
    scene_statement_of(account->account);
    return account->account;
}

uint32_t scene_line(uint8_t account, const char *day, int64_t cents, uint8_t kind) {
    bankbook_book *book = scene_book();
    bankbook_line *held;
    if (book->n_lines >= BOOKS_LINES_MAX) return 0;
    held = &book->lines[book->n_lines++];
    memset(held, 0, sizeof *held);
    held->line.line = book->n_lines;
    held->line.statement = account;
    held->line.account = account;
    held->line.kind = kind;
    held->line.booked_day = scene_day(day);
    held->line.amount_cents = cents;
    held->line.balance_cents = BANKBOOK_NO_BALANCE;
    held->line.rows = 1;
    held->line.seq = (uint16_t)held->line.line;
    held->line.bank_ref[0] = (uint8_t)held->line.line;
    held->line.bank_ref[1] = (uint8_t)(held->line.line >> 8);
    return held->line.line;
}

static bool scene_put_text(bankbook_line *held, uint32_t place, const char *text, uint8_t *length) {
    size_t bytes = text == NULL ? 0 : strlen(text);
    bankbook_book *book = scene_book();
    if (bytes == 0) return true;
    if (bytes > UINT8_MAX || book->pool_used + bytes > BANKBOOK_POOL_BYTES) return false;
    memcpy(book->pool + book->pool_used, text, bytes);
    held->text_at[place] = book->pool_used;
    book->pool_used += (uint32_t)bytes;
    *length = (uint8_t)bytes;
    return true;
}

bool scene_line_texts(uint32_t line, const char *name, const char *reference, const char *party) {
    bankbook_line *held;
    if (line == 0 || line > scene_book()->n_lines) return false;
    held = &scene_book()->lines[line - 1u];
    if (!scene_put_text(held, 0, name, &held->line.name_len)) return false;
    if (!scene_put_text(held, 1, reference, &held->line.reference_len)) return false;
    return scene_put_text(held, 2, party, &held->line.party_account_len);
}

bool scene_card_night(uint32_t line, const char *night, uint16_t rows) {
    if (line == 0 || line > scene_book()->n_lines) return false;
    scene_book()->lines[line - 1u].line.flags = BOOKS_LINE_AGGREGATE;
    scene_book()->lines[line - 1u].line.value_day = scene_day(night);
    scene_book()->lines[line - 1u].line.rows = rows;
    return true;
}

uint32_t scene_cash(const char *night, int32_t signed_cents, uint8_t kind, uint8_t category) {
    money_ledger_shared_ledger *ledger = scene_ledger();
    money_ledger_shared_record *entry;
    if (ledger->n_entries >= LEDGER_SHARED_ENTRIES_CAP || signed_cents == 0 || signed_cents == INT32_MIN) return 0;
    entry = &ledger->entries[ledger->n_entries++];
    memset(entry, 0, sizeof *entry);
    entry->night = scene_day(night);
    entry->amount_cents = signed_cents < 0 ? -signed_cents : signed_cents;
    entry->direction = signed_cents < 0 ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN;
    entry->kind = kind;
    entry->category = category;
    entry->recorded_by = SCENE_PERSON;
    return ledger->n_entries;
}

bool scene_void_cash(uint32_t entry) {
    money_ledger_shared_ledger *ledger = scene_ledger();
    if (entry == 0 || entry > ledger->n_entries) return false;
    ledger->entries[entry - 1u].flags = (uint8_t)(ledger->entries[entry - 1u].flags | LEDGER_SHARED_FLAG_VOIDED);
    return true;
}
