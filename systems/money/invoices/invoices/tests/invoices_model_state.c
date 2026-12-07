#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_model.h"

enum { POOL = 524288, RECORDS = 8192, IBANS = 1024, ENTRIES = 6144, REQUESTS = 2048 };

static const uint32_t model_lowest[5] = {0, 0, 0x80, 0x800, 0x10000};

static int model_lead_length(unsigned char lead) {
    if (lead < 0x80) return 1;
    if (lead < 0xC2) return 0;
    if (lead < 0xE0) return 2;
    if (lead < 0xF0) return 3;
    return lead < 0xF5 ? 4 : 0;
}

static int model_utf8_length(const unsigned char *bytes, uint32_t left) {
    int length = model_lead_length(bytes[0]);
    uint32_t value;
    if (length <= 1 || (uint32_t)length > left) return length > 1 ? 0 : length;
    value = bytes[0] & (0x7Fu >> length);
    for (int place = 1; place < length; place++) {
        if ((bytes[place] & 0xC0) != 0x80) return 0;
        value = (value << 6) | (bytes[place] & 0x3Fu);
    }
    if (value < model_lowest[length] || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return 0;
    return length;
}

bool model_text_ok(model_text text) {
    uint32_t place = 0;
    while (place < text.length) {
        int length;
        if (text.bytes[place] < 0x20 || text.bytes[place] == 0x7F) return false;
        length = model_utf8_length(text.bytes + place, text.length - place);
        if (length == 0) return false;
        place += (uint32_t)length;
    }
    return true;
}

static bool model_upper(unsigned char letter) {
    return letter >= 'A' && letter <= 'Z';
}

static bool model_digit(unsigned char letter) {
    return letter >= '0' && letter <= '9';
}

bool model_drive_ok(model_text text) {
    for (uint32_t place = 0; place < text.length; place++) {
        unsigned char letter = text.bytes[place];
        bool lower = letter >= 'a' && letter <= 'z';
        if (!model_upper(letter) && !lower && !model_digit(letter) && letter != '-' && letter != '_') return false;
    }
    return true;
}

static bool model_pattern(const unsigned char *text, uint32_t length, const char *pattern) {
    for (uint32_t place = 0; place < length; place++) {
        char want = pattern[place < strlen(pattern) ? place : strlen(pattern) - 1u];
        bool upper = model_upper(text[place]);
        bool digit = model_digit(text[place]);
        if (want == 'A' && !upper) return false;
        if (want == '9' && !digit) return false;
        if (want == 'X' && !upper && !digit) return false;
    }
    return true;
}

bool model_vat_ok(model_text text) {
    if (text.length == 0) return true;
    return text.length >= 4 && text.length <= 14 && model_pattern(text.bytes, text.length, "AAX");
}

bool model_code_ok(uint8_t field, const char *text, uint32_t length) {
    const unsigned char *bytes = (const unsigned char *)text;
    if (length == 0) return true;
    if (field == INVOICES_FIELD_EIK) return (length == 9 || length == 13) && model_pattern(bytes, length, "9");
    if (field == INVOICES_FIELD_BIC) return (length == 8 || length == 11) && model_pattern(bytes, length, "AAAAX");
    return length >= 15 && length <= 34 && model_pattern(bytes, length, "AA99X");
}

uint32_t invoices_model_used(const money_invoices_slice *slice) {
    return slice->n_records > RECORDS ? RECORDS : slice->n_records;
}

const money_invoices_record *model_record(const money_invoices_slice *slice, uint32_t invoice) {
    if (invoice < 1 || invoice > invoices_model_used(slice)) return NULL;
    return &slice->records[invoice - 1];
}

uint32_t model_free(const money_invoices_slice *slice) {
    return slice->text_used >= POOL ? 0 : POOL - slice->text_used;
}

uint32_t model_need(const money_invoices_slice *slice, uint32_t invoice, uint8_t slot, uint32_t length) {
    const money_invoices_record *record = model_record(slice, invoice);
    uint32_t room = 0;
    if (record != NULL && record->text[slot].offset <= POOL &&
        (uint32_t)record->text[slot].capacity <= POOL - record->text[slot].offset) {
        room = record->text[slot].capacity;
    }
    return length > room ? length : 0;
}

bool model_iban_lost(const money_invoices_slice *slice, const char *iban, uint32_t length) {
    uint32_t held = slice->n_ibans > IBANS ? IBANS : slice->n_ibans;
    if (length == 0 || slice->n_ibans < IBANS) return false;
    for (uint32_t entry = 0; entry < held; entry++) {
        if (slice->ibans[entry].length == length && memcmp(slice->ibans[entry].iban, iban, length) == 0) return false;
    }
    return true;
}

uint8_t invoices_model_state(const money_invoices_record *record) {
    if (record->verdict == 2) return INVOICES_NOT_INVOICE;
    if (record->verdict == 1 || record->corrected != 0) return INVOICES_READ;
    return record->reader_state;
}

uint8_t invoices_model_request_status(const money_bank_bank *bank, uint32_t request) {
    uint32_t used = bank->n_requests > REQUESTS ? REQUESTS : bank->n_requests;
    uint8_t status;
    if (request < 1 || request > used) return 0;
    status = bank->request[request - 1].status;
    return status >= 1 && status <= 3 ? status : 0;
}

const money_ledger_shared_record *model_entry(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    if (entry < 1 || entry > ledger->n_entries || entry > ENTRIES) return NULL;
    return &ledger->entries[entry - 1];
}

bool model_live(const model_world *world, const money_invoices_record *record) {
    const money_ledger_shared_record *entry;
    uint8_t status;
    if (record->paid_by == INVOICES_PAID_ELSEWHERE) return true;
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) {
        status = invoices_model_request_status(world->bank, record->paid_ref);
        return status == 1 || status == 2;
    }
    if (record->paid_by != INVOICES_PAID_BY_LEDGER) return false;
    entry = model_entry(world->ledger, record->paid_ref);
    return entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

uint8_t invoices_model_pay_state(const model_world *world, const money_invoices_record *record) {
    if (invoices_model_state(record) != INVOICES_READ || record->kind == INVOICES_KIND_CREDIT_NOTE) return INVOICES_PAY_NOT_PAYABLE;
    if (model_live(world, record)) {
        bool requested = record->paid_by == INVOICES_PAID_BY_REQUEST &&
                         invoices_model_request_status(world->bank, record->paid_ref) == 1;
        return requested ? INVOICES_PAY_REQUESTED : INVOICES_PAY_PAID;
    }
    return (record->flags & INVOICES_FLAG_PRINTED_PAID) != 0 ? INVOICES_PAY_PAID : INVOICES_PAY_UNPAID;
}
