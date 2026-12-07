#include <string.h>

#include "systems/money/books/view_lines/tests/view_lines_bench.h"
#include "systems/money/books/view_lines/tests/view_lines_fuzz_seed.h"

enum { ACCOUNTS_MAX = 5, STATEMENTS_MAX = 6, LINES_MAX_SEED = 40, BULK_EVERY = 256, BULK_LINES = 700, ENTRIES_MAX = 20 };

static const int64_t extremes[] = {0, 1, -1, 100, -100, 123456, -123456, INT64_MAX, INT64_MIN, INT64_MIN + 1, 10000000000, -10000000000};
static const char *const labels[] = {"main", "wallet-eur", "a;b", "leva", "x", "\x01\x7f\xff z", "twenty-chars-label-x"};
static const char *const names[] = {"", "Example Venue", "Ice Ltd", "\xc3\xa9 \x01\xff", "A very long counterparty name of 40 chars"};
static const char *const days[] = {"2026-10-28", "2026-11-01", "2026-11-03", "2026-11-04", "2026-11-15", "2026-11-30", "2026-12-01"};
static const uint16_t currencies[] = {978, 975, 840, 123, 978};

fuzz_cursor view_lines_fuzz_start(const uint8_t *data, size_t size) {
    fuzz_cursor source = {.data = data, .size = size, .state = 14695981039346656037u};
    for (size_t place = 0; place < size; place++) source.state = (source.state ^ data[place]) * 1099511628211u;
    return source;
}

uint8_t view_lines_fuzz_byte(fuzz_cursor *source) {
    if (source->index < source->size) return source->data[source->index++];
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (uint8_t)(source->state >> 24);
}

uint32_t view_lines_fuzz_pick(fuzz_cursor *source, size_t count) {
    return (uint32_t)(view_lines_fuzz_byte(source) % count);
}

uint32_t view_lines_fuzz_word(fuzz_cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)view_lines_fuzz_byte(source) << shift;
    return value;
}

int64_t view_lines_fuzz_wide(fuzz_cursor *source) {
    if (view_lines_fuzz_byte(source) % 3u == 0) return extremes[view_lines_fuzz_pick(source, sizeof extremes / sizeof extremes[0])];
    return (int64_t)((uint64_t)view_lines_fuzz_word(source) << 32 | view_lines_fuzz_word(source)) % 100000000;
}

static int64_t modest(fuzz_cursor *source) {
    return view_lines_fuzz_byte(source) % 8u == 0 ? view_lines_fuzz_wide(source) : (int64_t)(view_lines_fuzz_word(source) % 200001u) - 100000;
}

static void seed_accounts(fuzz_cursor *source) {
    uint32_t count = view_lines_fuzz_byte(source) % 32u == 0 ? 16u : view_lines_fuzz_byte(source) % ACCOUNTS_MAX;
    char text[24];
    for (uint32_t slot = 0; slot < count; slot++) {
        lines_account_seed seed = {.label = labels[view_lines_fuzz_pick(source, 7)], .kind = (uint8_t)view_lines_fuzz_pick(source, 6),
                                   .currency = currencies[view_lines_fuzz_pick(source, 5)], .opened = days[view_lines_fuzz_pick(source, 3)],
                                   .closed = view_lines_fuzz_byte(source) % 6u == 0 ? days[3 + view_lines_fuzz_pick(source, 4)] : NULL};
        if (count > ACCOUNTS_MAX) {
            memcpy(text, "acc-", 4);
            text[4] = (char)('a' + slot);
            text[5] = 0;
            seed.label = text;
        }
        seed.iban = view_lines_fuzz_byte(source) % 2u == 0 ? "BG80BNBG96611020345678" : NULL;
        (void)lines_account(&seed);
    }
}

static void seed_statements(fuzz_cursor *source) {
    uint32_t count = view_lines_fuzz_byte(source) % (STATEMENTS_MAX + 1u);
    for (uint32_t slot = 0; slot < count; slot++) {
        lines_statement_seed seed = {.account = (uint8_t)(1u + view_lines_fuzz_pick(source, lines_book()->n_accounts + 1u)),
                                     .from = days[1 + view_lines_fuzz_pick(source, 3)], .until = days[3 + view_lines_fuzz_pick(source, 4)],
                                     .opening_cents = modest(source), .closing_cents = modest(source),
                                     .n_lines = view_lines_fuzz_byte(source) % 5u, .file = view_lines_fuzz_byte(source) % 3u};
        if (lines_statement(&seed) != 0u && view_lines_fuzz_byte(source) % 8u == 0) lines_book()->statements[slot].void_reason = 1;
    }
}

static void seed_texts(fuzz_cursor *source, lines_line_seed *seed) {
    seed->name = names[view_lines_fuzz_pick(source, 5)];
    seed->reference = names[view_lines_fuzz_pick(source, 5)];
    seed->party_account = view_lines_fuzz_byte(source) % 2u == 0 ? "BG80BNBG96611020345678" : "";
}

static void seed_line(fuzz_cursor *source, uint32_t statements) {
    lines_line_seed seed = {.statement = (uint16_t)(1u + view_lines_fuzz_pick(source, statements)),
                            .booked = days[1 + view_lines_fuzz_pick(source, 6)],
                            .amount_cents = view_lines_fuzz_byte(source) % 6u == 0 ? view_lines_fuzz_wide(source) : modest(source),
                            .seq = (uint16_t)view_lines_fuzz_pick(source, 6), .kind = (uint8_t)view_lines_fuzz_pick(source, 16)};
    uint32_t line;
    seed_texts(source, &seed);
    line = lines_line(&seed);
    if (line == 0u) return;
    if (view_lines_fuzz_byte(source) % 6u == 0) lines_book()->lines[line - 1u].line.void_reason = (uint8_t)view_lines_fuzz_pick(source, 6);
    if (view_lines_fuzz_byte(source) % 8u == 0) {
        lines_book()->lines[line - 1u].line.flags = BOOKS_LINE_AGGREGATE;
        lines_book()->lines[line - 1u].line.rows = (uint16_t)view_lines_fuzz_word(source);
        lines_book()->lines[line - 1u].line.value_day = view_lines_fuzz_byte(source) % 2u == 0 ? lines_day(days[2]) : 0;
    }
}

void fuzz_seed_book(fuzz_cursor *source, uint32_t run) {
    uint32_t count;
    seed_accounts(source);
    seed_statements(source);
    if (lines_book()->n_statements == 0u) return;
    count = run % BULK_EVERY == 0u ? BULK_LINES + view_lines_fuzz_word(source) % 300u : view_lines_fuzz_byte(source) % LINES_MAX_SEED;
    for (uint32_t slot = 0; slot < count; slot++) seed_line(source, lines_book()->n_statements);
}

static lines_entry_seed entry_seed(fuzz_cursor *source) {
    lines_entry_seed seed = {.night = days[1 + view_lines_fuzz_pick(source, 6)], .direction = (uint8_t)(1u + view_lines_fuzz_pick(source, 2)),
                             .amount_cents = (int32_t)(view_lines_fuzz_word(source) % 200000u),
                             .category = (uint8_t)(1u + view_lines_fuzz_pick(source, 3)),
                             .flags = view_lines_fuzz_byte(source) % 5u == 0 ? LEDGER_SHARED_FLAG_VOIDED : 0u,
                             .counterparty = names[view_lines_fuzz_pick(source, 5)]};
    if (view_lines_fuzz_byte(source) % 8u == 0) seed.direction = (uint8_t)view_lines_fuzz_pick(source, 4);
    if (view_lines_fuzz_byte(source) % 8u == 0) seed.amount_cents = (int32_t)view_lines_fuzz_word(source);
    if (view_lines_fuzz_byte(source) % 8u == 0) seed.category = (uint8_t)view_lines_fuzz_pick(source, 14);
    if (strlen(seed.counterparty) > 32u) seed.counterparty = "Short";
    return seed;
}

void fuzz_seed_cash(fuzz_cursor *source) {
    uint32_t count = view_lines_fuzz_byte(source) % ENTRIES_MAX;
    for (uint32_t slot = 0; slot < count; slot++) {
        lines_entry_seed seed = entry_seed(source);
        (void)lines_entry(&seed);
    }
}

static void add_member(recon_matches *matches, uint32_t match, const recon_member *given) {
    recon_member *member;
    recon_match *owner = &matches->matches[match - 1u];
    if (matches->n_members >= RECON_MEMBERS_CAP) return;
    member = &matches->members[matches->n_members++];
    *member = *given;
    member->match = match;
    if (owner->first == 0u) owner->first = matches->n_members;
    if (owner->last != 0u) matches->members[owner->last - 1u].next = matches->n_members;
    owner->last = matches->n_members;
    owner->n_members++;
}

static int64_t add_wrapped(int64_t first, int64_t second) {
    return (int64_t)((uint64_t)first + (uint64_t)second);
}

static void allocate_line(recon_matches *matches, const recon_member *member, int64_t share, fuzz_cursor *source) {
    if (member->kind != BOOKS_MEMBER_LINE || member->ref < 1u || member->ref > lines_book()->n_lines) return;
    matches->line_allocated[member->ref - 1u] = add_wrapped(matches->line_allocated[member->ref - 1u], share);
    if (view_lines_fuzz_byte(source) % 6u == 0) matches->line_unbalanced[member->ref - 1u] = 1;
}

static void allocate_cash(recon_matches *matches, const recon_member *member, int64_t share, fuzz_cursor *source) {
    if (member->kind != BOOKS_MEMBER_CASH || member->ref < 1u || member->ref > lines_ledger()->n_entries) return;
    matches->cash_allocated[member->ref - 1u] = add_wrapped(matches->cash_allocated[member->ref - 1u], share);
    if (view_lines_fuzz_byte(source) % 6u == 0) matches->cash_unbalanced[member->ref - 1u] = 1;
}

static void allocate(recon_matches *matches, const recon_member *member, fuzz_cursor *source) {
    int64_t share = view_lines_fuzz_byte(source) % 4u == 0 ? modest(source) : member->amount_cents;
    allocate_line(matches, member, share, source);
    allocate_cash(matches, member, share, source);
}

static uint8_t member_kind(fuzz_cursor *source) {
    uint8_t pick = view_lines_fuzz_byte(source) % 8u;
    if (pick < 3u) return BOOKS_MEMBER_LINE;
    if (pick < 5u) return BOOKS_MEMBER_CASH;
    return pick < 7u ? BOOKS_MEMBER_REASON : (uint8_t)(1u + view_lines_fuzz_pick(source, 6));
}

static recon_member member_of(fuzz_cursor *source) {
    recon_member member = {.kind = member_kind(source)};
    int64_t amount = 0;
    member.ref = 1u + view_lines_fuzz_pick(source, 45);
    if (member.kind == BOOKS_MEMBER_LINE && member.ref <= lines_book()->n_lines) bankbook_line_euro(lines_book(), member.ref, &amount);
    if (member.kind == BOOKS_MEMBER_CASH && member.ref <= lines_ledger()->n_entries) {
        amount = lines_ledger()->entries[member.ref - 1u].amount_cents;
    }
    if (member.kind == BOOKS_MEMBER_REASON) {
        member.reason = view_lines_fuzz_byte(source) % 2u == 0 ? BOOKS_REASON_OWN_TRANSFER : (uint8_t)(1u + view_lines_fuzz_pick(source, 8));
        amount = view_lines_fuzz_byte(source) % 8u == 0 ? view_lines_fuzz_wide(source) : (int64_t)view_lines_fuzz_pick(source, 5) * 100 - 200;
    }
    member.amount_cents = amount;
    return member;
}

void fuzz_seed_matches(fuzz_cursor *source) {
    recon_matches *matches = lines_matches();
    uint32_t count = view_lines_fuzz_byte(source) % 12u;
    for (uint32_t slot = 0; slot < count; slot++) {
        uint32_t members = 1u + view_lines_fuzz_byte(source) % 4u;
        recon_match *held = &matches->matches[matches->n_matches++];
        memset(held, 0, sizeof *held);
        held->flags = (uint16_t)((view_lines_fuzz_byte(source) % 4u != 0 ? RECON_MATCH_BALANCED : 0u) | (view_lines_fuzz_byte(source) % 8u == 0
                ? RECON_MATCH_DISSOLVED : 0u));
        held->month_day = lines_day(days[1 + view_lines_fuzz_pick(source, 3)]);
        for (uint32_t place = 0; place < members; place++) {
            recon_member member = member_of(source);
            add_member(matches, matches->n_matches, &member);
            allocate(matches, &member, source);
        }
    }
}

static void poke_statement(fuzz_cursor *source, uint8_t pick) {
    bankbook_book *book = lines_book();
    if (book->n_statements == 0u) return;
    if (pick == 1u) book->statements[view_lines_fuzz_pick(source, book->n_statements)].closing_cents = view_lines_fuzz_wide(source);
    else book->statements[view_lines_fuzz_pick(source, book->n_statements)].opening_cents = view_lines_fuzz_wide(source);
}

static void poke_account(fuzz_cursor *source, uint8_t pick) {
    bankbook_book *book = lines_book();
    uint32_t accounts = book->n_accounts < 16u ? book->n_accounts : 16u;
    if (pick == 6u && accounts > 0u) book->accounts[view_lines_fuzz_pick(source, accounts)].label_len = (uint8_t)view_lines_fuzz_pick(source, 64);
    if (pick == 7u && view_lines_fuzz_byte(source) % 4u == 0) book->n_accounts = view_lines_fuzz_word(source);
}

static void poke_book(fuzz_cursor *source, uint8_t pick) {
    bankbook_book *book = lines_book();
    if (pick == 0u && book->n_lines > 0u) book->lines[view_lines_fuzz_word(source) % book->n_lines].line.amount_cents = view_lines_fuzz_wide(source);
    else if (pick == 1u || pick == 2u) poke_statement(source, pick);
    else poke_account(source, pick);
}

static void poke_matches(fuzz_cursor *source, uint8_t pick) {
    recon_matches *matches = lines_matches();
    if (pick == 3u && view_lines_fuzz_byte(source) % 3u == 0) matches->n_matches = view_lines_fuzz_word(source);
    else if (pick == 4u && view_lines_fuzz_byte(source) % 3u == 0) matches->n_members = view_lines_fuzz_word(source);
    else if (pick == 5u && matches->n_members > 0u) matches->members[view_lines_fuzz_pick(source, matches->n_members)].next = view_lines_fuzz_word(source) % 8u;
}

void view_lines_fuzz_poke(fuzz_cursor *source) {
    uint32_t count = view_lines_fuzz_byte(source) % 6u;
    for (uint32_t slot = 0; slot < count; slot++) {
        uint8_t pick = view_lines_fuzz_byte(source) % 8u;
        if (pick >= 3u && pick <= 5u) poke_matches(source, pick);
        else poke_book(source, pick);
    }
}
