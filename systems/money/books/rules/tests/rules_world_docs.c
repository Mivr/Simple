#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/rules/tests/rules_world.h"

enum { WORLD_NOON_S = 43200, WORLD_SECONDS = 1790000000 };

static bool world_put_number(money_invoices_record *record, const char *number) {
    money_invoices_slice *slice = world_invoices();
    size_t bytes = number == NULL ? 0 : strlen(number);
    money_invoices_text *ref = &record->text[MONEY_INVOICES_SLOT_NUMBER];
    if (bytes == 0) return true;
    if (bytes > UINT16_MAX || slice->text_used + bytes > MONEY_INVOICES_POOL_BYTES) return false;
    memcpy(slice->pool + slice->text_used, number, bytes);
    ref->offset = slice->text_used;
    ref->length = (uint16_t)bytes;
    ref->capacity = (uint16_t)bytes;
    slice->text_used += (uint32_t)bytes;
    return true;
}

static bool world_put_iban(money_invoices_record *record, const char *iban) {
    money_invoices_slice *slice = world_invoices();
    size_t bytes = iban == NULL ? 0 : strlen(iban);
    money_invoices_iban *entry;
    if (bytes == 0) return true;
    if (bytes > INVOICES_IBAN_MAX || slice->n_ibans >= MONEY_INVOICES_IBANS_CAP) return false;
    entry = &slice->ibans[slice->n_ibans++];
    memcpy(entry->iban, iban, bytes);
    entry->length = (uint8_t)bytes;
    record->iban = (uint16_t)slice->n_ibans;
    return true;
}

uint32_t rules_world_invoice(int32_t gross_cents, uint8_t kind, const char *number, const char *iban) {
    money_invoices_slice *slice = world_invoices();
    money_invoices_record *record;
    if (slice->n_records >= MONEY_INVOICES_CAP) return 0;
    record = &slice->records[slice->n_records++];
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->kind = kind;
    record->gross_cents = gross_cents;
    record->currency = WORLD_EUR;
    record->seen_utc = WORLD_SECONDS;
    if (!world_put_number(record, number) || !world_put_iban(record, iban)) return 0;
    return slice->n_records;
}

bool world_invoice_day(uint32_t invoice, const char *day) {
    if (invoice == 0 || invoice > world_invoices()->n_records) return false;
    world_invoices()->records[invoice - 1u].issued_day = rules_world_day(day);
    return true;
}

static bool world_link(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    if (invoice == 0 || invoice > world_invoices()->n_records) return false;
    world_invoices()->records[invoice - 1u].paid_by = paid_by;
    world_invoices()->records[invoice - 1u].paid_ref = reference;
    return true;
}

bool world_link_cash(uint32_t invoice, uint32_t entry) {
    return world_link(invoice, INVOICES_PAID_BY_LEDGER, entry);
}

bool world_link_request(uint32_t invoice, uint32_t request) {
    return world_link(invoice, INVOICES_PAID_BY_REQUEST, request);
}

uint32_t world_request(int32_t cents, const char *iban, const char *requested_day) {
    money_bank_bank *held = world_bank();
    money_bank_request *record;
    size_t bytes = iban == NULL ? 0 : strlen(iban);
    if (held->n_requests >= MONEY_BANK_REQUESTS_CAP || bytes > BANK_IBAN_MAX) return 0;
    record = &held->request[held->n_requests++];
    memset(record, 0, sizeof *record);
    record->request = held->n_requests;
    record->requested_by = WORLD_PERSON;
    record->requested_utc = eutime_local_to_utc(rules_world_day(requested_day), WORLD_NOON_S, MONEY_BANK_UTC_OFFSET_S);
    record->amount_cents = cents;
    record->status = MONEY_BANK_REQUESTED;
    record->iban_len = (uint8_t)bytes;
    if (bytes > 0) memcpy(record->iban, iban, bytes);
    return held->n_requests;
}

bool world_request_status(uint32_t request, uint8_t status) {
    if (request == 0 || request > world_bank()->n_requests) return false;
    world_bank()->request[request - 1u].status = status;
    return true;
}
