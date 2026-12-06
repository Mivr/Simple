#include <stdint.h>

#include "systems/money/shared/money_invoices/money_invoices.h"

static const char *const kind_names[] = {NULL, "invoice", "credit_note", "debit_note", "proforma"};

core_str_t money_invoices_kind_name(uint8_t kind) {
    if (kind == 0 || kind >= sizeof kind_names / sizeof kind_names[0]) return (core_str_t){NULL, 0};
    return core_str_from_cstr(kind_names[kind]);
}
