#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static const char *const field_words[] = {
    "supplier_name", "supplier_eik", "supplier_vat_number", "iban",     "bic",           "invoice_number",
    "issue_date",    "tax_event_date", "due_date",          "net",      "vat",           "gross",
    "currency",      "payment_method", "document_kind",     "paid_on_document", "path",   "drive_file_id",
    "reader_note",   "note",
};

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static bool euro_of(int64_t cents, uint16_t currency, int64_t expected) {
    int64_t euro = 12345;
    return invoices_to_euro(cents, currency, &euro) && euro == expected;
}

static void t_every_field_name_goes_both_ways(ctest_t *test) {
    uint8_t field, found;
    for (field = 1; field <= 20; field++) {
        found = 0;
        CHECK(test, invfx_is(invoices_field_name(field), field_words[field - 1u]));
        CHECK(test, invoices_field_from_name(word(field_words[field - 1u]), &found));
        CHECK_EQ_U64(test, found, field);
    }
    CHECK_EQ_U64(test, invoices_field_name(0).len, 0);
    CHECK_EQ_U64(test, invoices_field_name(21).len, 0);
    CHECK(test, !invoices_field_from_name(word("extractors"), &found));
    CHECK(test, !invoices_field_from_name(word("Gross"), &found));
    CHECK(test, !invoices_field_from_name(word("gross"), NULL));
}

static void t_states_kinds_methods_and_mimes_have_their_words(ctest_t *test) {
    uint8_t value = 0;
    CHECK(test, invfx_is(invoices_state_name(INVOICES_NEW), "new"));
    CHECK(test, invfx_is(invoices_state_name(INVOICES_READ), "read"));
    CHECK(test, invfx_is(invoices_state_name(INVOICES_UNREADABLE), "unreadable"));
    CHECK(test, invfx_is(invoices_state_name(INVOICES_NOT_INVOICE), "not_an_invoice"));
    CHECK(test, invfx_is(invoices_state_name(INVOICES_SKIPPED), "skipped"));
    CHECK_EQ_U64(test, invoices_state_name(6).len + invoices_state_name(0).len, 0);
    CHECK(test, invfx_is(invoices_kind_name(INVOICES_KIND_CREDIT_NOTE), "credit_note"));
    CHECK(test, invoices_kind_from_name(word("proforma"), &value) && value == INVOICES_KIND_PROFORMA);
    CHECK(test, invoices_kind_from_name(word("debit_note"), &value) && value == INVOICES_KIND_DEBIT_NOTE);
    CHECK(test, invoices_kind_from_name(word("invoice"), &value) && value == INVOICES_KIND_INVOICE);
    CHECK(test, !invoices_kind_from_name(word("receipt"), &value));
    CHECK_EQ_U64(test, invoices_kind_name(5).len, 0);
    CHECK(test, invfx_is(invoices_method_name(INVOICES_METHOD_BANK), "bank_transfer"));
    CHECK_EQ_U64(test, invoices_method_name(INVOICES_METHOD_NONE).len, 0);
    CHECK(test, invoices_method_from_name(word("cash"), &value) && value == INVOICES_METHOD_CASH);
    CHECK(test, invoices_method_from_name(word("card"), &value) && value == INVOICES_METHOD_CARD);
    CHECK(test, invoices_method_from_name(word("other"), &value) && value == INVOICES_METHOD_OTHER);
    CHECK(test, !invoices_method_from_name(word("cheque"), &value));
    CHECK(test, invfx_is(invoices_mime_name(INVOICES_MIME_SHEET), "sheet"));
    CHECK(test, invfx_is(invoices_mime_name(INVOICES_MIME_OTHER), "other"));
    CHECK_EQ_U64(test, invoices_mime_name(6).len, 0);
}

static void t_mime_types_map_to_their_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, invoices_mime_from_type(word("application/pdf")), INVOICES_MIME_PDF);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("image/jpeg")), INVOICES_MIME_IMAGE);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("Image/PNG")), INVOICES_MIME_IMAGE);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("application/vnd.ms-excel")), INVOICES_MIME_SHEET);
    CHECK_EQ_U64(test,
                 invoices_mime_from_type(word("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet")),
                 INVOICES_MIME_SHEET);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("application/vnd.oasis.opendocument.spreadsheet")),
                 INVOICES_MIME_SHEET);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("text/csv")), INVOICES_MIME_SHEET);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("application/msword")), INVOICES_MIME_DOCUMENT);
    CHECK_EQ_U64(test,
                 invoices_mime_from_type(
                     word("application/vnd.openxmlformats-officedocument.wordprocessingml.document")),
                 INVOICES_MIME_DOCUMENT);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("application/vnd.oasis.opendocument.text")),
                 INVOICES_MIME_DOCUMENT);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("text/plain")), INVOICES_MIME_DOCUMENT);
}

static void t_mime_parameters_case_and_unknown_types(ctest_t *test) {
    CHECK_EQ_U64(test, invoices_mime_from_type(word("text/plain; charset=utf-8")), INVOICES_MIME_DOCUMENT);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("APPLICATION/PDF;name=x.pdf")), INVOICES_MIME_PDF);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("application/zip")), INVOICES_MIME_OTHER);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("image/")), INVOICES_MIME_OTHER);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("")), INVOICES_MIME_OTHER);
    CHECK_EQ_U64(test, invoices_mime_from_type(word("application/pdfx")), INVOICES_MIME_OTHER);
}

static void t_currencies_go_both_ways(ctest_t *test) {
    static const char *const codes[] = {"EUR", "BGN", "USD", "GBP", "CHF", "RON", "PLN",
                                        "CZK", "HUF", "SEK", "DKK", "NOK", "TRY"};
    static const uint16_t numbers[] = {978, 975, 840, 826, 756, 946, 985, 203, 348, 752, 208, 578, 949};
    size_t row;
    uint16_t currency = 0;
    for (row = 0; row < sizeof numbers / sizeof numbers[0]; row++) {
        CHECK(test, invfx_is(invoices_currency_code(numbers[row]), codes[row]));
        CHECK(test, invoices_currency_from_code(word(codes[row]), &currency));
        CHECK_EQ_U64(test, currency, numbers[row]);
    }
    CHECK_EQ_U64(test, invoices_currency_code(392).len, 0);
    CHECK(test, !invoices_currency_from_code(word("eur"), &currency));
    CHECK(test, !invoices_currency_from_code(word("JPY"), &currency));
}

static void t_euro_amounts_convert_bgn_at_the_fixed_rate(ctest_t *test) {
    int64_t euro = 99;
    CHECK(test, euro_of(43738, INVOICES_CURRENCY_EUR, 43738));
    CHECK(test, euro_of(-500, INVOICES_CURRENCY_EUR, -500));
    CHECK(test, euro_of(85543, INVOICES_CURRENCY_BGN, 43737));
    CHECK(test, euro_of(-85543, INVOICES_CURRENCY_BGN, -43737));
    CHECK(test, euro_of(1, INVOICES_CURRENCY_BGN, 1));
    CHECK(test, euro_of(-1, INVOICES_CURRENCY_BGN, -1));
    CHECK(test, euro_of(196, INVOICES_CURRENCY_BGN, 100));
    CHECK(test, euro_of(195583, INVOICES_CURRENCY_BGN, 100000));
    CHECK(test, euro_of(0, INVOICES_CURRENCY_BGN, 0));
    CHECK(test, !invoices_to_euro(10000, 840, &euro));
    CHECK_EQ_I64(test, euro, 0);
    CHECK(test, !invoices_to_euro(10000, 0, &euro));
    CHECK(test, !invoices_to_euro(INT64_MAX, INVOICES_CURRENCY_BGN, &euro));
    CHECK(test, !invoices_to_euro(100, INVOICES_CURRENCY_EUR, NULL));
}

static void t_eiks_follow_their_check_digits(ctest_t *test) {
    CHECK(test, invoices_eik_valid(word("204123454")));
    CHECK(test, invoices_eik_valid(word("175032867")));
    CHECK(test, invoices_eik_valid(word("301186429")));
    CHECK(test, invoices_eik_valid(word("100000086")));
    CHECK(test, invoices_eik_valid(word("100000550")));
    CHECK(test, invoices_eik_valid(word("2041234540008")));
    CHECK(test, invoices_eik_valid(word("2041234540122")));
    CHECK(test, invoices_eik_valid(word("2041234540070")));
    CHECK(test, !invoices_eik_valid(word("204123455")));
    CHECK(test, !invoices_eik_valid(word("100000081")));
    CHECK(test, !invoices_eik_valid(word("2041234540009")));
    CHECK(test, !invoices_eik_valid(word("2041234550008")));
    CHECK(test, !invoices_eik_valid(word("20412345")));
    CHECK(test, !invoices_eik_valid(word("20412345400")));
    CHECK(test, !invoices_eik_valid(word("20412345A")));
    CHECK(test, !invoices_eik_valid(word("")));
}

static void t_ibans_follow_the_iso_check(ctest_t *test) {
    char made[INVFX_IBAN_BYTES];
    CHECK(test, invoices_iban_valid(word("BG31XMPL96611012345678")));
    CHECK(test, invoices_iban_valid(word("BG70XMPL96611087654321")));
    CHECK(test, invoices_iban_valid(word("BG42ZZBK40021000000555")));
    CHECK(test, !invoices_iban_valid(word("BG31XMPL96611012345679")));
    CHECK(test, !invoices_iban_valid(word("BG31XMPL9661101234567")));
    CHECK(test, !invoices_iban_valid(word("bg31xmpl96611012345678")));
    CHECK(test, !invoices_iban_valid(word("BG31 XMPL96611012345678")));
    CHECK(test, !invoices_iban_valid(word("BG31XMPL96611012345678000000000000")));
    CHECK(test, !invoices_iban_valid(word("")));
    invfx_make_iban(9001, made);
    CHECK(test, invoices_iban_valid(word(made)));
    CHECK_EQ_U64(test, strlen(made), 22);
}

CTEST_SUITE("invoices_names",
    {"every_field_name_goes_both_ways", t_every_field_name_goes_both_ways},
    {"states_kinds_methods_and_mimes_have_their_words", t_states_kinds_methods_and_mimes_have_their_words},
    {"mime_types_map_to_their_kinds", t_mime_types_map_to_their_kinds},
    {"mime_parameters_case_and_unknown_types", t_mime_parameters_case_and_unknown_types},
    {"currencies_go_both_ways", t_currencies_go_both_ways},
    {"euro_amounts_convert_bgn_at_the_fixed_rate", t_euro_amounts_convert_bgn_at_the_fixed_rate},
    {"eiks_follow_their_check_digits", t_eiks_follow_their_check_digits},
    {"ibans_follow_the_iso_check", t_ibans_follow_the_iso_check})
