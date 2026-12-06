#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/view/argcode/argcode.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { INVOICES_ASK_KIND_ROOM = 8 };

typedef enum invoices_ask_shape {
    INVOICES_ASK_SHAPE_TEXT,
    INVOICES_ASK_SHAPE_EIK,
    INVOICES_ASK_SHAPE_VAT,
    INVOICES_ASK_SHAPE_IBAN,
    INVOICES_ASK_SHAPE_BIC,
    INVOICES_ASK_SHAPE_DAY,
    INVOICES_ASK_SHAPE_AMOUNT,
    INVOICES_ASK_SHAPE_CURRENCY,
    INVOICES_ASK_SHAPE_METHOD,
    INVOICES_ASK_SHAPE_KIND,
    INVOICES_ASK_SHAPE_FLAG
} invoices_ask_shape;

typedef struct invoices_ask_row {
    args_field field;
    invoices_ask_shape shape;
} invoices_ask_row;

typedef struct invoices_ask_currency_row {
    const char *code;
    uint16_t number;
} invoices_ask_currency_row;

static const char invoices_ask_only_read[] = ": give reading fields only with outcome read.";

static const invoices_ask_row invoices_ask_rows[INVOICES_FIELDS] = {
    {{.name = "supplier_name", .wrong = "supplier_name: give 1 to 120 bytes of text without line breaks.", .low = 1,
      .high = INVOICES_SUPPLIER_MAX}, INVOICES_ASK_SHAPE_TEXT},
    {{.name = "supplier_eik", .wrong = "supplier_eik: give 9 or 13 digits.", .low = 1}, INVOICES_ASK_SHAPE_EIK},
    {{.name = "supplier_vat_number",
      .wrong = "supplier_vat_number: give 4 to 14 letters and digits starting with two letters, for example BG204123454.",
      .low = 1}, INVOICES_ASK_SHAPE_VAT},
    {{.name = "iban",
      .wrong = "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.",
      .low = 1}, INVOICES_ASK_SHAPE_IBAN},
    {{.name = "bic", .wrong = "bic: give 8 or 11 letters and digits starting with four letters.", .low = 1},
     INVOICES_ASK_SHAPE_BIC},
    {{.name = "invoice_number", .wrong = "invoice_number: give 1 to 32 bytes of text without line breaks.", .low = 1,
      .high = INVOICES_NUMBER_MAX}, INVOICES_ASK_SHAPE_TEXT},
    {{.name = "issue_date", .wrong = "issue_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
     INVOICES_ASK_SHAPE_DAY},
    {{.name = "tax_event_date",
      .wrong = "tax_event_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."}, INVOICES_ASK_SHAPE_DAY},
    {{.name = "due_date", .wrong = "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
     INVOICES_ASK_SHAPE_DAY},
    {{.name = "net", .wrong = "net: give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.",
      .low = -INVOICES_AMOUNT_MAX_CENTS, .high = INVOICES_AMOUNT_MAX_CENTS}, INVOICES_ASK_SHAPE_AMOUNT},
    {{.name = "vat", .wrong = "vat: give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.",
      .low = -INVOICES_AMOUNT_MAX_CENTS, .high = INVOICES_AMOUNT_MAX_CENTS}, INVOICES_ASK_SHAPE_AMOUNT},
    {{.name = "gross",
      .wrong = "gross: give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.",
      .low = -INVOICES_AMOUNT_MAX_CENTS, .high = INVOICES_AMOUNT_MAX_CENTS}, INVOICES_ASK_SHAPE_AMOUNT},
    {{.name = "currency", .wrong = "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY."},
     INVOICES_ASK_SHAPE_CURRENCY},
    {{.name = "payment_method", .wrong = "payment_method: give bank_transfer, card, cash or other."},
     INVOICES_ASK_SHAPE_METHOD},
    {{.name = "document_kind", .wrong = "document_kind: give invoice, credit_note, debit_note or proforma."},
     INVOICES_ASK_SHAPE_KIND},
    {{.name = "paid_on_document", .wrong = "paid_on_document: give true or false."}, INVOICES_ASK_SHAPE_FLAG},
};

const char *const invoices_ask_field_names[INVOICES_FIELDS] = {
    "supplier_name", "supplier_eik", "supplier_vat_number", "iban",  "bic",      "invoice_number",
    "issue_date",    "tax_event_date", "due_date",          "net",   "vat",      "gross",
    "currency",      "payment_method", "document_kind",     "paid_on_document"};

static const char *const invoices_ask_method_words[] = {"bank_transfer", "card", "cash", "other"};
static const args_keys invoices_ask_methods = {.names = invoices_ask_method_words, .count = 4};

static const invoices_ask_currency_row invoices_ask_currencies[] = {
    {"EUR", 978}, {"BGN", 975}, {"USD", 840}, {"GBP", 826}, {"CHF", 756}, {"RON", 946}, {"PLN", 985},
    {"CZK", 203}, {"HUF", 348}, {"SEK", 752}, {"DKK", 208}, {"NOK", 578}, {"TRY", 949},
};

uint16_t invoices_ask_currency_of(core_str_t code) {
    for (size_t index = 0; index < sizeof invoices_ask_currencies / sizeof invoices_ask_currencies[0]; index++) {
        if (core_str_eq(code, core_str_from_cstr(invoices_ask_currencies[index].code))) {
            return invoices_ask_currencies[index].number;
        }
    }
    return 0;
}

static args_rc invoices_ask_word(args_reader *reader, const invoices_ask_row *row, bool clearing, core_str_t *word) {
    args_field field = row->field;
    if (clearing) field.low = 0;
    switch (row->shape) {
    case INVOICES_ASK_SHAPE_EIK: return argcode_eik_shape(reader, &field, word);
    case INVOICES_ASK_SHAPE_VAT: return argcode_vat(reader, &field, word);
    case INVOICES_ASK_SHAPE_IBAN: return argcode_iban_shape(reader, &field, word);
    case INVOICES_ASK_SHAPE_BIC: return argcode_bic(reader, &field, word);
    default: return argtext_printable(reader, &field, word);
    }
}

static args_rc invoices_ask_day(args_reader *reader, const args_field *field, bool clearing, int32_t *day) {
    const json_value_t *value = args_value(reader, field->name);
    core_str_t text = {NULL, 0};
    if (clearing && value != NULL && json_get_str(value, &text) && text.len == 0u) {
        *day = 0;
        return ARGS_GIVEN;
    }
    return argday_day_2000(reader, field, day);
}

static args_rc invoices_ask_amount(args_reader *reader, const args_field *field, int32_t *cents) {
    int64_t amount = 0;
    args_rc given = argnum_amount_12(reader, field, &amount);
    if (given == ARGS_GIVEN) *cents = (int32_t)amount;
    return given;
}

static args_rc invoices_ask_currency(args_reader *reader, const args_field *field, uint16_t *currency) {
    core_str_t code = {NULL, 0};
    args_rc given = argcode_currency(reader, field, &code);
    if (given == ARGS_GIVEN) *currency = invoices_ask_currency_of(code);
    return given;
}

static args_rc invoices_ask_pick(args_reader *reader, const args_field *field, const args_keys *words, uint8_t *value) {
    argpick_choice choice = {.words = words};
    args_rc given = argpick_exact_word(reader, field, &choice);
    if (given == ARGS_GIVEN) *value = (uint8_t)(choice.choice + 1u);
    return given;
}

static args_rc invoices_ask_kind(args_reader *reader, const args_field *field, uint8_t *value) {
    const char *words[INVOICES_ASK_KIND_ROOM];
    args_keys kinds = {.names = words, .count = 0};
    for (uint8_t kind = 1; kind <= INVOICES_ASK_KIND_ROOM && money_invoices_kind_name(kind).len > 0; kind++) {
        words[kinds.count] = money_invoices_kind_name(kind).ptr;
        kinds.count++;
    }
    return invoices_ask_pick(reader, field, &kinds, value);
}

static args_rc invoices_ask_flag(args_reader *reader, const args_field *field, uint8_t *flags) {
    bool paid = false;
    args_rc given = args_bool(reader, field, &paid);
    if (given == ARGS_GIVEN && paid) *flags |= INVOICES_FLAG_PRINTED_PAID;
    return given;
}

static args_rc invoices_ask_parse(args_reader *reader, invoices_ask_values *values, uint8_t field) {
    const invoices_ask_row *row = &invoices_ask_rows[field - 1u];
    switch (row->shape) {
    case INVOICES_ASK_SHAPE_DAY:
        return invoices_ask_day(reader, &row->field, values->clearing != 0u, &values->days[field - INVOICES_ASK_WORDS - 1u]);
    case INVOICES_ASK_SHAPE_AMOUNT:
        return invoices_ask_amount(reader, &row->field, &values->cents[field - MONEY_INVOICES_FIELD_NET]);
    case INVOICES_ASK_SHAPE_CURRENCY: return invoices_ask_currency(reader, &row->field, &values->currency);
    case INVOICES_ASK_SHAPE_METHOD: return invoices_ask_pick(reader, &row->field, &invoices_ask_methods, &values->method);
    case INVOICES_ASK_SHAPE_KIND: return invoices_ask_kind(reader, &row->field, &values->kind);
    case INVOICES_ASK_SHAPE_FLAG: return invoices_ask_flag(reader, &row->field, &values->flags);
    default: return invoices_ask_word(reader, row, values->clearing != 0u, &values->words[field - 1u]);
    }
}

void invoices_ask_values_read(const invoices_ask_run *run, bool read_outcome, invoices_ask_values *values) {
    for (uint8_t field = 1; field <= INVOICES_FIELDS && !args_failing(run->reader); field++) {
        const char *name = invoices_ask_rows[field - 1u].field.name;
        if (args_value(run->reader, name) == NULL) continue;
        if (!read_outcome) {
            args_fail_named(run->reader, name, invoices_ask_only_read);
            return;
        }
        if (invoices_ask_parse(run->reader, values, field) == ARGS_GIVEN) values->given |= (uint16_t)(1u << (field - 1u));
    }
}
