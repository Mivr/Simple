#include <string.h>

#include "systems/money/books/rules/tests/rules_fuzz.h"
#include "systems/money/books/rules/tests/rules_world.h"

enum { FUZZ_REFS = 32 };

static uint32_t fuzz_cut(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static void fuzz_clear_book(void) {
    bankbook_book *book = rules_world_book();
    memset(book->accounts, 0, sizeof book->accounts);
    memset(book->lines, 0, fuzz_cut(book->n_lines, BOOKS_LINES_MAX) * sizeof book->lines[0]);
    memset(book->pool, 0, fuzz_cut(book->pool_used, BANKBOOK_POOL_BYTES));
    book->n_accounts = 0;
    book->n_lines = 0;
    book->pool_used = 0;
}

static void fuzz_clear_matches(void) {
    recon_matches *matches = world_matches();
    memset(matches->line_allocated, 0, FUZZ_REFS * sizeof matches->line_allocated[0]);
    memset(matches->cash_allocated, 0, FUZZ_REFS * sizeof matches->cash_allocated[0]);
    memset(matches->invoice_allocated, 0, FUZZ_REFS * sizeof matches->invoice_allocated[0]);
    memset(matches->request_allocated, 0, FUZZ_REFS * sizeof matches->request_allocated[0]);
    memset(matches->line_unbalanced, 0, FUZZ_REFS);
    memset(matches->cash_unbalanced, 0, FUZZ_REFS);
    memset(matches->matches, 0, FUZZ_REFS * sizeof matches->matches[0]);
    memset(matches->members, 0, FUZZ_REFS * sizeof matches->members[0]);
    matches->n_matches = 0;
    matches->n_members = 0;
}

static void fuzz_clear(void) {
    money_invoices_slice *invoices = world_invoices();
    fuzz_clear_book();
    fuzz_clear_matches();
    memset(world_ledger()->entries, 0, fuzz_cut(world_ledger()->n_entries, LEDGER_SHARED_ENTRIES_CAP) * sizeof(money_ledger_shared_record));
    world_ledger()->n_entries = 0;
    memset(invoices->records, 0, fuzz_cut(invoices->n_records, MONEY_INVOICES_CAP) * sizeof invoices->records[0]);
    memset(invoices->ibans, 0, fuzz_cut(invoices->n_ibans, MONEY_INVOICES_IBANS_CAP) * sizeof invoices->ibans[0]);
    memset(invoices->pool, 0, fuzz_cut(invoices->text_used, MONEY_INVOICES_POOL_BYTES));
    invoices->n_records = 0;
    invoices->n_ibans = 0;
    invoices->text_used = 0;
    memset(world_bank()->request, 0, fuzz_cut(world_bank()->n_requests, MONEY_BANK_REQUESTS_CAP) * sizeof(money_bank_request));
    world_bank()->n_requests = 0;
    memset(world_draft(), 0, sizeof(recon_draft));
    world_use_draft(false);
}

static void fuzz_build_line(const model_line *line, uint32_t ref) {
    books_bankbook_line_set *held;
    rules_fuzz_require(rules_world_line(line->account, "2026-11-01", line->cents, line->kind) == ref);
    rules_fuzz_require(world_line_texts(ref, "Party", model_references[line->reference], model_parties[line->party]));
    held = &rules_world_book()->lines[ref - 1u].line;
    held->booked_day = line->day;
    held->seq = line->seq;
    held->flags = line->aggregate != 0 ? BOOKS_LINE_AGGREGATE : 0;
    held->value_day = line->value_day;
    held->void_reason = line->voided != 0 ? BOOKS_VOID_DUPLICATE : 0;
    world_matches()->line_allocated[ref - 1u] = line->allocated;
    world_matches()->line_unbalanced[ref - 1u] = line->unbalanced;
}

static void fuzz_build_entry(const model_entry *entry, uint32_t ref) {
    money_ledger_shared_record *held;
    rules_fuzz_require(rules_world_cash("2026-11-01", -1, entry->kind, entry->category) == ref);
    held = &world_ledger()->entries[ref - 1u];
    held->night = entry->night;
    held->amount_cents = entry->amount;
    held->direction = entry->outgoing != 0 ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN;
    held->flags = entry->voided != 0 ? LEDGER_SHARED_FLAG_VOIDED : 0;
    world_matches()->cash_allocated[ref - 1u] = entry->allocated;
    world_matches()->cash_unbalanced[ref - 1u] = entry->unbalanced;
}

static void fuzz_build_invoice(const model_invoice *invoice, uint32_t ref) {
    money_invoices_record *held;
    rules_fuzz_require(rules_world_invoice(invoice->gross, invoice->kind, model_numbers[invoice->number], model_parties[invoice->iban]) == ref);
    held = &world_invoices()->records[ref - 1u];
    held->issued_day = invoice->day;
    held->paid_by = invoice->link;
    held->paid_ref = invoice->link != 0 ? invoice->link_ref : 0;
    world_matches()->invoice_allocated[ref - 1u] = invoice->allocated;
}

static void fuzz_hold_request(uint32_t ref, uint8_t matched) {
    recon_matches *matches = world_matches();
    recon_member *member = &matches->members[matches->n_members++];
    recon_match *match = &matches->matches[matches->n_matches++];
    match->flags = matched == 2 ? RECON_MATCH_DISSOLVED : 0;
    match->n_members = 1;
    member->match = matches->n_matches;
    member->kind = BOOKS_MEMBER_REQUEST;
    member->ref = ref;
}

static void fuzz_build_request(const model_request *request, uint32_t ref) {
    money_bank_request *held;
    rules_fuzz_require(world_request(request->amount, model_parties[request->iban], "2026-11-01") == ref);
    held = &world_bank()->request[ref - 1u];
    held->requested_utc = request->utc;
    held->status = request->status;
    if (request->iban_len == MODEL_IBAN_BAD) held->iban_len = MODEL_IBAN_BAD;
    world_matches()->request_allocated[ref - 1u] = request->allocated;
    if (request->matched != 0) fuzz_hold_request(ref, request->matched);
}

void rules_fuzz_build(const model_world *world) {
    fuzz_clear();
    for (uint32_t account = 0; account < MODEL_ACCOUNTS; account++) {
        rules_fuzz_require(rules_world_account("acct", world->account_kind[account], WORLD_EUR) == account + 1u);
    }
    for (uint32_t ref = 1; ref <= world->n_lines; ref++) fuzz_build_line(&world->lines[ref - 1u], ref);
    for (uint32_t ref = 1; ref <= world->n_entries; ref++) fuzz_build_entry(&world->entries[ref - 1u], ref);
    for (uint32_t ref = 1; ref <= world->n_invoices; ref++) fuzz_build_invoice(&world->invoices[ref - 1u], ref);
    for (uint32_t ref = 1; ref <= world->n_requests; ref++) fuzz_build_request(&world->requests[ref - 1u], ref);
    for (uint32_t place = 0; place < world->n_draft; place++) {
        const model_drafted *drafted = &world->draft[place];
        rules_fuzz_require(world_draft_member(drafted->kind, drafted->ref, drafted->cents));
    }
    world_use_draft(world->draft_used);
}
