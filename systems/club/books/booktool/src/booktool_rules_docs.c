#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_match.h"

enum { COMBINATION_MIN = 2, NUMBER_DIGITS_MAX = 48 };

typedef struct {
    size_t count;
    uint32_t ids[BOOKTOOL_IBAN_INVOICES_MAX];
    int32_t days[BOOKTOOL_IBAN_INVOICES_MAX];
} booktool_oldest_t;

static booktool_candidate_t candidate_of(uint8_t rule, uint8_t kind) {
    booktool_candidate_t made;
    memset(&made, 0, sizeof made);
    made.rule = rule;
    made.kind = kind;
    return made;
}

static void keep(booktool_item_t *item, const booktool_candidate_t *found, size_t *seen) {
    if (item->n_candidates < BOOKTOOL_CANDIDATES_MAX) item->candidates[item->n_candidates++] = *found;
    (*seen)++;
}

static bool request_fits(const booktool_run_t *run, const bankbook_line_t *line, core_str_t party, uint32_t request) {
    const payreq_record_t *record = payreq_get(run->requests, request);
    payreq_status_t status = payreq_status(run->requests, request, NULL);
    int32_t requested;
    if (record == NULL || (status != PAYREQ_REQUESTED && status != PAYREQ_PAID)) return false;
    if (record->amount_cents != -booktool_open(run, RECON_LINE, line->line)) return false;
    if (record->iban_len != party.len || memcmp(record->iban, party.ptr, party.len) != 0) return false;
    requested = eutime_local_day(record->requested_utc, CLUB_UTC_OFFSET_S);
    if (requested > line->booked_day || requested < line->booked_day - BOOKTOOL_REQUEST_DAYS) return false;
    return booktool_first_match_of(run, RECON_REQUEST, request) == 0;
}

static bool request_by_iban(const booktool_run_t *run, const bankbook_line_t *line, booktool_item_t *item) {
    core_str_t party = bankbook_text(run->book, line->line, BANKBOOK_TEXT_PARTY_ACCOUNT);
    booktool_candidate_t found = candidate_of(5, RECON_REQUEST);
    size_t seen = 0, position;
    uint32_t request;
    if (run->requests == NULL || party.len == 0) return false;
    for (request = 1; request <= payreq_count(run->requests) && request <= PAYREQ_CAP; request++) {
        if (!request_fits(run, line, party, request)) continue;
        found.refs[0] = request;
        found.n_refs = 1;
        keep(item, &found, &seen);
    }
    for (position = 0; position < item->n_candidates; position++) item->candidates[position].certain = seen == 1;
    return seen > 0;
}

static bool invoice_open(const booktool_run_t *run, uint32_t invoice, int64_t *open) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    int64_t gross = invoices_gross_cents(run->invoices, invoice);
    if (record == NULL || gross == 0 || invoices_state(run->invoices, invoice) != INVOICES_READ) return false;
    if (record->kind == INVOICES_KIND_PROFORMA) return false;
    *open = booktool_open(run, RECON_INVOICE, invoice);
    return *open != 0 && (*open > 0) == (gross > 0);
}

static bool same_iban(const booktool_run_t *run, uint32_t invoice, core_str_t party) {
    core_str_t iban = invoices_iban(run->invoices, invoice);
    return iban.len == party.len && iban.len > 0 && memcmp(iban.ptr, party.ptr, party.len) == 0;
}

static void keep_oldest(const booktool_run_t *run, booktool_oldest_t *oldest, uint32_t invoice) {
    int32_t day = invoices_date(run->invoices, invoice);
    size_t at = oldest->count;
    if (at == BOOKTOOL_IBAN_INVOICES_MAX && day >= oldest->days[at - 1u]) return;
    if (at == BOOKTOOL_IBAN_INVOICES_MAX) at--;
    while (at > 0 && oldest->days[at - 1u] > day) {
        oldest->ids[at] = oldest->ids[at - 1u];
        oldest->days[at] = oldest->days[at - 1u];
        at--;
    }
    oldest->ids[at] = invoice;
    oldest->days[at] = day;
    if (oldest->count < BOOKTOOL_IBAN_INVOICES_MAX) oldest->count++;
}

static bool next_combination(size_t *picks, size_t size, size_t count) {
    size_t position = size, after;
    while (position > 0) {
        position--;
        if (picks[position] >= count - size + position) continue;
        picks[position]++;
        for (after = position + 1u; after < size; after++) picks[after] = picks[after - 1u] + 1u;
        return true;
    }
    return false;
}

static bool sums_to(const booktool_run_t *run, const booktool_oldest_t *oldest, const size_t *picks, size_t size,
                    int64_t target) {
    int64_t sum = 0, open = 0;
    size_t position;
    for (position = 0; position < size; position++) {
        if (!invoice_open(run, oldest->ids[picks[position]], &open)) return false;
        sum += open;
    }
    return sum == target;
}

static bool combination(const booktool_run_t *run, const booktool_oldest_t *oldest, int64_t target,
                        booktool_candidate_t *found) {
    size_t picks[BOOKTOOL_CANDIDATES_MAX], size, position;
    for (size = COMBINATION_MIN; size <= BOOKTOOL_CANDIDATES_MAX && size <= oldest->count; size++) {
        for (position = 0; position < size; position++) picks[position] = position;
        do {
            if (!sums_to(run, oldest, picks, size, target)) continue;
            for (position = 0; position < size; position++) found->refs[position] = oldest->ids[picks[position]];
            found->n_refs = (uint8_t)size;
            return true;
        } while (next_combination(picks, size, oldest->count));
    }
    return false;
}

static bool invoice_by_iban(const booktool_run_t *run, const bankbook_line_t *line, booktool_item_t *item) {
    core_str_t party = bankbook_text(run->book, line->line, BANKBOOK_TEXT_PARTY_ACCOUNT);
    booktool_candidate_t found = candidate_of(6, RECON_INVOICE);
    booktool_oldest_t oldest;
    int64_t target = -booktool_open(run, RECON_LINE, line->line), open = 0;
    size_t seen = 0;
    uint32_t invoice;
    oldest.count = 0;
    if (party.len == 0) return false;
    for (invoice = 1; invoice <= run->invoices->n_records && invoice <= INVOICES_CAP; invoice++) {
        if (!invoice_open(run, invoice, &open) || !same_iban(run, invoice, party)) continue;
        keep_oldest(run, &oldest, invoice);
        if (open != target) continue;
        found.refs[0] = invoice;
        found.n_refs = 1;
        keep(item, &found, &seen);
    }
    if (seen > 0 || !combination(run, &oldest, target, &found)) return seen > 0;
    keep(item, &found, &seen);
    return true;
}

static size_t digits_of(core_str_t number, char *digits, size_t cap) {
    size_t position, written = 0;
    for (position = 0; position < number.len; position++) {
        if (number.ptr[position] < '0' || number.ptr[position] > '9') continue;
        if (written == cap) return 0;
        digits[written++] = number.ptr[position];
    }
    return written;
}

static bool holds(core_str_t text, const char *part, size_t length) {
    size_t at;
    for (at = 0; length > 0 && at + length <= text.len; at++) {
        if (memcmp(text.ptr + at, part, length) == 0) return true;
    }
    return false;
}

static bool number_in(const booktool_run_t *run, uint32_t invoice, core_str_t reference) {
    char digits[NUMBER_DIGITS_MAX];
    size_t length;
    if (run->invoice_texts == NULL) return false;
    length = digits_of(invoices_text(run->invoice_texts, invoice, INVOICES_FIELD_NUMBER), digits, sizeof digits);
    return holds(reference, digits, length);
}

static bool invoice_by_number(const booktool_run_t *run, const bankbook_line_t *line, booktool_item_t *item) {
    core_str_t reference = bankbook_text(run->book, line->line, BANKBOOK_TEXT_REFERENCE);
    booktool_candidate_t found = candidate_of(7, RECON_INVOICE);
    int64_t target = -booktool_open(run, RECON_LINE, line->line), open = 0;
    size_t seen = 0;
    uint32_t invoice;
    if (reference.len == 0) return false;
    for (invoice = 1; invoice <= run->invoices->n_records && invoice <= INVOICES_CAP; invoice++) {
        if (!invoice_open(run, invoice, &open) || open != target || !number_in(run, invoice, reference)) continue;
        found.refs[0] = invoice;
        found.n_refs = 1;
        keep(item, &found, &seen);
    }
    return seen > 0;
}

bool booktool_invoice_rules(const booktool_run_t *run, booktool_item_t *item) {
    const bankbook_line_t *line = bankbook_line(run->book, item->item);
    if (line == NULL || run->invoices == NULL) return false;
    return request_by_iban(run, line, item) || invoice_by_iban(run, line, item) || invoice_by_number(run, line, item);
}

size_t booktool_linked_invoices(const booktool_run_t *run, uint32_t entry, uint32_t *out, size_t cap) {
    if (run->invoices == NULL) return 0;
    return invoices_of_ledger_entry(run->invoices, entry, out, cap);
}

static bool linked_sum(const booktool_run_t *run, uint32_t entry) {
    uint32_t linked[BOOKTOOL_LINKED_MAX];
    size_t count = booktool_linked_invoices(run, entry, linked, BOOKTOOL_LINKED_MAX), position;
    int64_t sum = 0, open = 0;
    if (count == 0 || count > BOOKTOOL_LINKED_MAX) return false;
    for (position = 0; position < count; position++) {
        if (!invoice_open(run, linked[position], &open)) return false;
        sum += open;
    }
    return sum == -booktool_open(run, RECON_CASH, entry);
}

bool booktool_cash_rules(const booktool_run_t *run, booktool_item_t *item) {
    const ledger_record_t *entry = run->ledger == NULL ? NULL : ledger_entry(run->ledger, item->item);
    booktool_candidate_t found = candidate_of(8, RECON_INVOICE);
    uint32_t linked = 0;
    size_t seen = 0;
    if (entry == NULL) return false;
    found.certain = true;
    if (linked_sum(run, item->item)) {
        keep(item, &found, &seen);
        return true;
    }
    found = candidate_of(9, RECON_REASON);
    found.reason = RECON_REASON_COUNT_DIFFERENCE;
    found.certain = entry->kind == LEDGER_KIND_CORRECTION;
    if (entry->kind != LEDGER_KIND_CORRECTION) {
        if (entry->category != LEDGER_CATEGORY_STAFF_ADVANCE) return false;
        if (booktool_linked_invoices(run, item->item, &linked, 1) != 0) return false;
        found.reason = RECON_REASON_UNDOCUMENTED;
        found.undocumented = RECON_UNDOCUMENTED_SHIFT_PAY;
        found.night = entry->night;
    }
    keep(item, &found, &seen);
    return true;
}
