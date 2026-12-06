#include "systems/money/books/books_labels/books_labels.h"

enum { BOOKS_LABELS_HUNDRED = 100, BOOKS_LABELS_TENS = 10 };

static const char *const books_labels_vendors[] = {"other", "datecs", "daisy", "other"};
static const char *const books_labels_registers[] = {"other", "door", "bar", "other"};
static const char *const books_labels_invoice_kinds[] = {"", "invoice", "credit_note", "debit_note", "proforma"};

static void books_labels_put_numbered(rows *builder, books_labels_keys keys, const char *word, uint32_t number) {
    rows_literal(builder, word);
    rows_unsigned(builder, keys.number, number);
}

void books_labels_put_account(rows *builder, books_labels_keys keys, core_str_t label, uint32_t account) {
    if (label.ptr == NULL || label.len == 0u) {
        books_labels_put_numbered(builder, keys, "account ", account);
        return;
    }
    rows_text(builder, keys.label, label);
}

void books_labels_put_account_held(rows *builder, books_labels_keys keys, core_str_t label, uint32_t account) {
    if (label.ptr == NULL) {
        books_labels_put_numbered(builder, keys, "account ", account);
        return;
    }
    rows_text(builder, keys.label, label);
}

void books_labels_put_device(rows *builder, books_labels_keys keys, core_str_t label, uint32_t device) {
    if (label.ptr == NULL || label.len == 0u) {
        books_labels_put_numbered(builder, keys, "device ", device);
        return;
    }
    rows_text(builder, keys.label, label);
}

void books_labels_put_person(rows *builder, books_labels_keys keys, const money_venue_venue *venue, uint32_t person) {
    core_str_t name;
    if (person == 0u) {
        rows_literal(builder, "nobody");
        return;
    }
    name = money_venue_person_name(venue, person);
    if (name.len > 0u) {
        rows_text(builder, keys.name, name);
        return;
    }
    books_labels_put_numbered(builder, keys, "person ", person);
}

const char *books_labels_vendor_word(uint8_t vendor) {
    return vendor < sizeof books_labels_vendors / sizeof books_labels_vendors[0] ? books_labels_vendors[vendor] : "other";
}

const char *books_labels_register_word(uint8_t register_kind) {
    size_t count = sizeof books_labels_registers / sizeof books_labels_registers[0];
    return register_kind < count ? books_labels_registers[register_kind] : "other";
}

const char *books_labels_kind_word(uint8_t kind) {
    return kind == BOOKS_LABELS_REPORT_VAT ? "vat" : "payments";
}

core_str_t books_labels_invoice_kind_word(uint8_t kind) {
    size_t count = sizeof books_labels_invoice_kinds / sizeof books_labels_invoice_kinds[0];
    return core_str_from_cstr(kind < count ? books_labels_invoice_kinds[kind] : "");
}

void books_labels_put_rate(rows *builder, uint8_t key, uint16_t rate) {
    char decimals[3] = {(char)('0' + (rate % BOOKS_LABELS_HUNDRED) / BOOKS_LABELS_TENS), (char)('0' + rate % BOOKS_LABELS_TENS), 0};
    rows_unsigned(builder, key, rate / BOOKS_LABELS_HUNDRED);
    rows_literal(builder, ".");
    rows_literal(builder, decimals);
}
