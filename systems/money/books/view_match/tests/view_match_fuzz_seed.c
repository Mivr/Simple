#include <string.h>

#include "systems/money/books/view_match/tests/view_match_bench.h"
#include "systems/money/books/view_match/tests/view_match_fuzz_seed.h"

static const int64_t extremes[] = {0, 1, -1, 100, -100, 123456, -123456, INT64_MAX, INT64_MIN, INT64_MIN + 1};
static const char *const days[] = {"2026-10-28", "2026-11-01", "2026-11-03", "2026-11-15", "2026-11-30", "2026-12-01"};
static const char *const names[] = {"", "Example Ltd", "Ice;Ltd", "A very long counterparty name of 40 chars"};
static const uint16_t currencies[] = {978, 975, 840, 123};

fuzz_cursor match_fuzz_start(const uint8_t *data, size_t size) {
    fuzz_cursor source = {.data = data, .size = size, .state = 14695981039346656037u};
    for (size_t place = 0; place < size; place++) source.state = (source.state ^ data[place]) * 1099511628211u;
    return source;
}

uint8_t match_fuzz_byte(fuzz_cursor *source) {
    if (source->index < source->size) return source->data[source->index++];
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (uint8_t)(source->state >> 24);
}

uint32_t match_fuzz_pick(fuzz_cursor *source, size_t count) {
    return (uint32_t)(match_fuzz_byte(source) % count);
}

uint32_t match_fuzz_word(fuzz_cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)match_fuzz_byte(source) << shift;
    return value;
}

int64_t fuzz_wide(fuzz_cursor *source) {
    if (match_fuzz_byte(source) % 3u == 0) return extremes[match_fuzz_pick(source, sizeof extremes / sizeof extremes[0])];
    return (int64_t)((uint64_t)match_fuzz_word(source) << 32 | match_fuzz_word(source)) % 100000000;
}

static int64_t modest(fuzz_cursor *source) {
    return match_fuzz_byte(source) % 8u == 0 ? fuzz_wide(source) : (int64_t)(match_fuzz_word(source) % 200001u) - 100000;
}

static void seed_book(fuzz_cursor *source) {
    vm_account_seed account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    uint32_t total = match_fuzz_pick(source, 12) == 0u ? FUZZ_FLOOD : FUZZ_LINES;
    vm_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = total};
    vm_account(&account);
    account.label = "leva;two";
    account.currency = currencies[match_fuzz_pick(source, 4)];
    vm_account(&account);
    vm_statement(&statement);
    for (uint32_t place = 0; place < total; place++) {
        vm_line_seed line = {.statement = 1, .booked = days[match_fuzz_pick(source, 6)], .seq = (uint16_t)(place + 1u),
                             .kind = (uint8_t)(1u + match_fuzz_pick(source, 5)), .amount_cents = modest(source),
                             .name = names[match_fuzz_pick(source, 4)], .reference = names[match_fuzz_pick(source, 4)],
                             .party_account = match_fuzz_pick(source, 3) == 0u ? "BG95EXMP12341012345678" : NULL};
        vm_line(&line);
    }
    for (uint32_t place = 0; place < total; place++) {
        books_bankbook_line_set *held = &vm_book()->lines[place].line;
        if (match_fuzz_pick(source, 8) == 0u) held->void_reason = (uint8_t)(1u + match_fuzz_pick(source, 5));
        if (match_fuzz_pick(source, 8) == 0u) held->flags |= BOOKS_LINE_AGGREGATE;
        if ((held->flags & BOOKS_LINE_AGGREGATE) != 0u) held->rows = (uint16_t)match_fuzz_pick(source, 40);
        if ((held->flags & BOOKS_LINE_AGGREGATE) != 0u && match_fuzz_pick(source, 2) == 0u) held->value_day = vm_day(days[match_fuzz_pick(source, 6)]);
    }
}

static void seed_cash(fuzz_cursor *source) {
    for (uint32_t place = 0; place < FUZZ_ENTRIES; place++) {
        vm_entry_seed entry = {.night = days[match_fuzz_pick(source, 6)], .direction = (uint8_t)(1u + match_fuzz_pick(source, 2)),
                               .amount_cents = (int32_t)(match_fuzz_word(source) % 100000u), .category = (uint8_t)match_fuzz_pick(source, 8),
                               .flags = match_fuzz_pick(source, 6) == 0u ? LEDGER_SHARED_FLAG_VOIDED : 0u,
                               .counterparty = names[match_fuzz_pick(source, 4)]};
        vm_entry(&entry);
    }
}

static void seed_documents(fuzz_cursor *source) {
    money_invoices_slice *invoices = vm_invoices();
    money_bank_bank *bank = vm_bank();
    for (uint32_t place = 0; place < FUZZ_INVOICES; place++) {
        invoices->records[place].gross_cents = match_fuzz_pick(source, 6) == 0u ? 0 : (int32_t)(match_fuzz_word(source) % 100000u);
        invoices->records[place].currency = currencies[match_fuzz_pick(source, 4)];
        invoices->records[place].verdict = match_fuzz_pick(source, 6) == 0u ? MONEY_INVOICES_VERDICT_NOT_INVOICE : MONEY_INVOICES_VERDICT_INVOICE;
    }
    invoices->n_records = FUZZ_INVOICES;
    for (uint32_t place = 0; place < FUZZ_REQUESTS; place++) {
        bank->request[place].amount_cents = (int32_t)(match_fuzz_word(source) % 100000u);
        bank->request[place].status = (uint8_t)match_fuzz_pick(source, 5);
    }
    bank->n_requests = FUZZ_REQUESTS;
    vm_venue()->people.person[0].number = 5;
    vm_venue()->people.person[0].active = 1;
    memcpy(vm_venue()->people.person[0].name, "Sample Person", 13);
    vm_venue()->people.n_people = 1;
}

static recon_member member_of(fuzz_cursor *source) {
    recon_member given = {.kind = (uint8_t)(1u + match_fuzz_pick(source, 5)), .ref = 1u + match_fuzz_pick(source, 3),
                          .amount_cents = modest(source)};
    if (given.kind == BOOKS_MEMBER_REASON) {
        given.ref = 0;
        given.reason = (uint8_t)(1u + match_fuzz_pick(source, 14));
        given.undocumented = (uint8_t)match_fuzz_pick(source, 4);
        given.night = match_fuzz_pick(source, 2) == 0u ? vm_day(days[match_fuzz_pick(source, 6)]) : 0;
        given.payee = match_fuzz_pick(source, 3) == 0u ? 5u + match_fuzz_pick(source, 2) : 0u;
    }
    return given;
}

static void seed_matches(fuzz_cursor *source) {
    uint32_t count = match_fuzz_pick(source, FUZZ_MATCHES + 1u);
    for (uint32_t place = 0; place < count; place++) {
        recon_member given[4];
        uint32_t members = 1u + match_fuzz_pick(source, 4);
        uint32_t match;
        for (uint32_t index = 0; index < members; index++) given[index] = member_of(source);
        match = vm_match_of(given, members);
        if (match_fuzz_pick(source, 6) == 0u) vm_matches()->matches[match - 1u].flags |= RECON_MATCH_DISSOLVED;
        if (match_fuzz_pick(source, 5) == 0u) vm_matches()->matches[match - 1u].flags &= (uint16_t)~RECON_MATCH_BALANCED;
        if (match_fuzz_pick(source, 3) == 0u) vm_matches()->matches[match - 1u].month_day = vm_day(days[match_fuzz_pick(source, 6)]);
        if (match_fuzz_pick(source, 3) == 0u) vm_matches()->invoice_allocated[match_fuzz_pick(source, 3)] = modest(source);
    }
}

void match_fuzz_seed_world(fuzz_cursor *source) {
    seed_book(source);
    seed_cash(source);
    seed_documents(source);
    seed_matches(source);
}
