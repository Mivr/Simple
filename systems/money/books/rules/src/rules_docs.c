#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/rules/src/rules_part.h"

static bool rules_same_iban(const money_bank_request *record, core_str_t party) {
    if (record->iban_len > BANK_IBAN_MAX || record->iban_len != party.len) return false;
    return memcmp(record->iban, party.ptr, party.len) == 0;
}

static bool rules_requested_in_time(const money_bank_request *record, int32_t booked_day) {
    int64_t requested = eutime_local_day(record->requested_utc, MONEY_BANK_UTC_OFFSET_S);
    return requested <= booked_day && requested >= (int64_t)booked_day - RULES_REQUEST_DAYS;
}

static bool rules_request_fits(const rules_inputs *reads, uint32_t mine, core_str_t party, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(reads->bank, request);
    money_bank_request_status status = money_bank_request_state(reads->bank, request, NULL);
    if (record == NULL || (status != MONEY_BANK_REQUESTED && status != MONEY_BANK_PAID)) return false;
    if (record->amount_cents != -rules_open(reads, BOOKS_MEMBER_LINE, mine)) return false;
    if (!rules_same_iban(record, party)) return false;
    if (!rules_requested_in_time(record, rules_line(reads, mine)->booked_day)) return false;
    return rules_first_match_of(reads, BOOKS_MEMBER_REQUEST, request) == 0;
}

static bool rules_request_by_iban(const rules_inputs *reads, rules_item *item) {
    core_str_t party = bankbook_text(reads->book, item->item, BOOKS_TEXT_PARTY_ACCOUNT);
    rules_candidate found = rules_candidate_of(RULES_REQUEST_BY_IBAN, BOOKS_MEMBER_REQUEST);
    uint32_t seen = 0, count = money_bank_request_count(reads->bank);
    if (party.len == 0) return false;
    for (uint32_t request = 1; request <= count && request <= MONEY_BANK_REQUESTS_CAP; request++) {
        if (!rules_request_fits(reads, item->item, party, request)) continue;
        found.refs[0] = request;
        found.ref_count = 1;
        rules_keep(item, &found, &seen);
    }
    rules_settle_certainty(item, seen);
    return seen > 0;
}

static bool rules_invoice_iban(const rules_inputs *reads, uint32_t invoice, core_str_t party) {
    core_str_t iban = money_invoices_iban_of(reads->invoices, invoice);
    return iban.len == party.len && iban.len > 0 && memcmp(iban.ptr, party.ptr, party.len) == 0;
}

static bool rules_invoice_by_iban(const rules_inputs *reads, rules_item *item) {
    core_str_t party = bankbook_text(reads->book, item->item, BOOKS_TEXT_PARTY_ACCOUNT);
    rules_candidate found = rules_candidate_of(RULES_INVOICE_BY_IBAN, BOOKS_MEMBER_INVOICE);
    int64_t target = -rules_open(reads, BOOKS_MEMBER_LINE, item->item), open = 0;
    uint32_t seen = 0, count = money_invoices_count(reads->invoices);
    rules_oldest oldest = {.count = 0};
    if (party.len == 0) return false;
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        if (!rules_invoice_open(reads, invoice, &open) || !rules_invoice_iban(reads, invoice, party)) continue;
        rules_keep_oldest(reads, &oldest, invoice);
        if (open != target) continue;
        found.refs[0] = invoice;
        found.ref_count = 1;
        rules_keep(item, &found, &seen);
    }
    if (seen > 0 || !rules_combination(reads, &oldest, target, &found)) return seen > 0;
    rules_keep(item, &found, &seen);
    return true;
}

static bool rules_invoice_by_number(const rules_inputs *reads, rules_item *item) {
    core_str_t reference = bankbook_text(reads->book, item->item, BOOKS_TEXT_REFERENCE);
    rules_candidate found = rules_candidate_of(RULES_INVOICE_BY_NUMBER, BOOKS_MEMBER_INVOICE);
    int64_t target = -rules_open(reads, BOOKS_MEMBER_LINE, item->item), open = 0;
    uint32_t seen = 0, count = money_invoices_count(reads->invoices);
    if (reference.len == 0) return false;
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        if (!rules_invoice_open(reads, invoice, &open) || open != target) continue;
        if (!rules_number_in(money_invoices_text_of(reads->invoices, invoice, INVOICES_FIELD_NUMBER), reference)) {
            continue;
        }
        found.refs[0] = invoice;
        found.ref_count = 1;
        rules_keep(item, &found, &seen);
    }
    return seen > 0;
}

bool rules_invoice_rules(const rules_inputs *reads, rules_item *item) {
    if (rules_line(reads, item->item) == NULL) return false;
    if (rules_request_by_iban(reads, item)) return true;
    return rules_invoice_by_iban(reads, item) || rules_invoice_by_number(reads, item);
}
