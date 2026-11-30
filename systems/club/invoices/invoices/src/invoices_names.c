#include "systems/club/invoices/invoices/invoices.h"

static core_str_t invoices_empty(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

core_str_t invoices_field_name(uint8_t field) {
    (void)field;
    return invoices_empty();
}

bool invoices_field_from_name(core_str_t name, uint8_t *field) {
    (void)name;
    (void)field;
    return false;
}

core_str_t invoices_state_name(uint8_t state) {
    (void)state;
    return invoices_empty();
}

core_str_t invoices_kind_name(uint8_t kind) {
    (void)kind;
    return invoices_empty();
}

bool invoices_kind_from_name(core_str_t name, uint8_t *kind) {
    (void)name;
    (void)kind;
    return false;
}

core_str_t invoices_method_name(uint8_t method) {
    (void)method;
    return invoices_empty();
}

bool invoices_method_from_name(core_str_t name, uint8_t *method) {
    (void)name;
    (void)method;
    return false;
}

core_str_t invoices_mime_name(uint8_t mime) {
    (void)mime;
    return invoices_empty();
}

uint8_t invoices_mime_from_type(core_str_t mime_type) {
    (void)mime_type;
    return 0;
}

core_str_t invoices_currency_code(uint16_t currency) {
    (void)currency;
    return invoices_empty();
}

bool invoices_currency_from_code(core_str_t code, uint16_t *currency) {
    (void)code;
    (void)currency;
    return false;
}

bool invoices_iban_valid(core_str_t iban) {
    (void)iban;
    return false;
}

bool invoices_eik_valid(core_str_t eik) {
    (void)eik;
    return false;
}

bool invoices_to_euro(int64_t cents, uint16_t currency, int64_t *euro_cents) {
    (void)cents;
    (void)currency;
    (void)euro_cents;
    return false;
}
