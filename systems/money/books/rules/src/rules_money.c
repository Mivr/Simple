#include <string.h>

#include "systems/money/books/rules/src/rules_part.h"

bool rules_is_money(uint8_t kind) {
    return kind == BOOKS_MEMBER_LINE || kind == BOOKS_MEMBER_CASH;
}

int64_t rules_line_euro(const rules_inputs *reads, uint32_t line) {
    int64_t euro = 0;
    if (reads == NULL || !bankbook_line_euro(reads->book, line, &euro)) return 0;
    return euro;
}

int64_t rules_cash_signed(const rules_inputs *reads, uint32_t entry) {
    const money_ledger_shared_record *record = rules_entry(reads, entry);
    if (record == NULL) return 0;
    if (record->direction == LEDGER_SHARED_IN) return record->amount_cents;
    return record->direction == LEDGER_SHARED_OUT ? -(int64_t)record->amount_cents : 0;
}

static bool rules_request_base(const rules_inputs *reads, uint32_t request, int64_t *base) {
    const money_bank_request *record = money_bank_request_of(reads->bank, request);
    uint32_t invoice = 0;
    if (record == NULL || money_invoices_of_request(reads->invoices, request, &invoice, 1) != 0) return false;
    *base = record->amount_cents;
    return true;
}

static bool rules_base_of(const rules_inputs *reads, uint8_t kind, uint32_t ref, int64_t *base) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: *base = rules_line_euro(reads, ref); return true;
    case BOOKS_MEMBER_CASH: *base = rules_cash_signed(reads, ref); return true;
    case BOOKS_MEMBER_INVOICE: *base = money_invoices_gross_cents(reads->invoices, ref); return true;
    case BOOKS_MEMBER_REQUEST: return rules_request_base(reads, ref, base);
    default: return false;
    }
}

static bool rules_drafted(const rules_inputs *reads, uint8_t kind, uint32_t ref, int64_t *sum) {
    uint32_t count;
    *sum = 0;
    if (reads->draft == NULL) return true;
    count = reads->draft->count < RECON_DRAFT_MAX ? reads->draft->count : RECON_DRAFT_MAX;
    for (uint32_t position = 0; position < count; position++) {
        const books_recon_member_added *member = &reads->draft->member[position];
        if (member->kind != kind || member->ref != ref) continue;
        if (!rules_add_checked(*sum, member->amount_cents, sum)) return false;
    }
    return true;
}

int64_t rules_open(const rules_inputs *reads, uint8_t kind, uint32_t ref) {
    int64_t base = 0, drafted = 0, held = 0, open = 0;
    if (reads == NULL || !rules_base_of(reads, kind, ref, &base)) return 0;
    if (!rules_drafted(reads, kind, ref, &drafted)) return 0;
    if (!rules_add_checked(recon_allocated_of(reads->matches, kind, ref), drafted, &held)) return 0;
    if (!rules_subtract_checked(base, held, &open) || open == INT64_MIN) return 0;
    return open;
}

int32_t rules_money_day(const rules_inputs *reads, uint8_t kind, uint32_t ref) {
    const books_bankbook_line_set *line;
    const money_ledger_shared_record *entry;
    if (kind == BOOKS_MEMBER_LINE) {
        line = rules_line(reads, ref);
        return line == NULL ? 0 : line->booked_day;
    }
    entry = kind == BOOKS_MEMBER_CASH ? rules_entry(reads, ref) : NULL;
    return entry == NULL ? 0 : entry->night;
}

bool rules_voided(const rules_inputs *reads, uint8_t kind, uint32_t ref) {
    const books_bankbook_line_set *line;
    const money_ledger_shared_record *entry;
    if (kind == BOOKS_MEMBER_LINE) {
        line = rules_line(reads, ref);
        return line != NULL && line->void_reason != 0;
    }
    entry = kind == BOOKS_MEMBER_CASH ? rules_entry(reads, ref) : NULL;
    return entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) != 0;
}

bool rules_settled(const rules_inputs *reads, uint8_t kind, uint32_t ref) {
    recon_line facts;
    if (rules_voided(reads, kind, ref)) return true;
    if (reads == NULL || reads->matches == NULL) return false;
    if (kind == BOOKS_MEMBER_CASH) return recon_cash_matched(reads->matches, reads->ledger, ref);
    if (kind != BOOKS_MEMBER_LINE) return false;
    facts = rules_line_facts(reads, ref);
    return recon_line_matched(reads->matches, &facts);
}

recon_line rules_line_facts(const rules_inputs *reads, uint32_t line) {
    const books_bankbook_line_set *held = rules_line(reads, line);
    recon_line facts;
    int64_t euro = 0;
    memset(&facts, 0, sizeof facts);
    if (held == NULL) return facts;
    facts.line = line;
    facts.known = 1;
    facts.booked_day = held->booked_day;
    facts.voided = held->void_reason != 0 ? 1u : 0u;
    facts.has_euro = bankbook_line_euro(reads->book, line, &euro) ? 1u : 0u;
    facts.euro_cents = euro;
    return facts;
}

uint32_t rules_first_match_of(const rules_inputs *reads, uint8_t kind, uint32_t ref) {
    recon_ref subject = {.ref = ref, .kind = kind};
    uint32_t first = 0;
    if (reads == NULL || recon_matches_of(reads->matches, subject, &first, 1) == 0) return 0;
    return first;
}

int64_t rules_reason_sign(uint8_t reason) {
    switch (reason) {
    case BOOKS_REASON_FEE:
    case BOOKS_REASON_SALARY:
    case BOOKS_REASON_CONTRIBUTIONS:
    case BOOKS_REASON_OTHER_TAX:
    case BOOKS_REASON_UNDOCUMENTED: return 1;
    case BOOKS_REASON_CARD_INCOME: return -1;
    default: return 0;
    }
}
