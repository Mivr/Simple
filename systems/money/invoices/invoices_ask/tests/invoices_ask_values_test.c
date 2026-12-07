#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"

static const char read_args[] =
    "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_name\":\"Example Trade Ltd\",\"supplier_eik\":\"301 186 429\","
    "\"supplier_vat_number\":\"bg301186429\",\"iban\":\"bg42 zzbk 4002 1000 0005 55\",\"bic\":\"zzbkbgsf\","
    "\"invoice_number\":\"77\",\"issue_date\":\"2026-11-02\",\"net\":100,\"vat\":20,\"gross\":120,"
    "\"currency\":\"EUR\",\"payment_method\":\"bank_transfer\",\"reason\":\"two pages\"}";

static bool opened(void) {
    if (!ask_bench_start()) return false;
    ask_bench_invoices_held(1);
    return true;
}

static void put_code(char *target, uint8_t *length, const char *code) {
    *length = (uint8_t)strlen(code);
    memcpy(target, code, *length);
}

static void t_codes_are_normalised_before_they_are_stored(ctest_t *test) {
    static const char *const texts[ASK_BENCH_PARTS] = {"Example Trade Ltd", "77", "BG301186429", "two pages"};
    invoices_submit_reading request = {.invoice = 1, .outcome = INVOICES_READ, .kind = INVOICES_KIND_INVOICE,
                                       .issued_day = 20759, .net_cents = 10000, .vat_cents = 2000,
                                       .gross_cents = 12000, .currency = 978, .method = INVOICES_METHOD_BANK};
    put_code(request.eik, &request.eik_len, "301186429");
    put_code(request.iban, &request.iban_len, "BG42ZZBK40021000000555");
    put_code(request.bic, &request.bic_len, "ZZBKBGSF");
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_reading(read_args, &request, texts));
}

static void t_each_outcome_is_recorded_with_its_word(ctest_t *test) {
    static const char *const blurred[ASK_BENCH_PARTS] = {NULL, NULL, NULL, "blurred"};
    static const char *const sheet[ASK_BENCH_PARTS] = {NULL, NULL, NULL, "a spreadsheet"};
    static const char *const delivery[ASK_BENCH_PARTS] = {NULL, NULL, NULL, "delivery note"};
    invoices_submit_reading request = {.invoice = 1, .outcome = INVOICES_UNREADABLE, .flags = INVOICES_FLAG_CLAUDE};
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_reading("{\"invoice_id\":1,\"outcome\":\"unreadable\",\"reason\":\"blurred\","
                                        "\"extractors\":\"local_and_claude\"}",
                                        &request, blurred));
    request = (invoices_submit_reading){.invoice = 1, .outcome = INVOICES_SKIPPED};
    CHECK(test, ask_bench_sends_reading("{\"invoice_id\":1,\"outcome\":\"skipped\",\"reason\":\"a spreadsheet\","
                                        "\"extractors\":\"local\"}",
                                        &request, sheet));
    request = (invoices_submit_reading){.invoice = 1, .outcome = INVOICES_NOT_INVOICE};
    CHECK(test, ask_bench_sends_reading("{\"invoice_id\":1,\"outcome\":\"not_an_invoice\",\"reason\":\"delivery note\"}",
                                        &request, delivery));
}

static void t_review_flags_and_confidences_are_carried(ctest_t *test) {
    static const char *const none[ASK_BENCH_PARTS] = {NULL};
    invoices_submit_reading request = {.invoice = 1, .outcome = INVOICES_READ, .kind = INVOICES_KIND_INVOICE,
                                       .net_cents = 1000, .vat_cents = 200, .gross_cents = 1300, .currency = 975,
                                       .method = INVOICES_METHOD_BANK, .review = 0x0A00};
    put_code(request.eik, &request.eik_len, "204123455");
    put_code(request.iban, &request.iban_len, "BG31XMPL96611012345679");
    request.confidence[9] = 90;
    request.confidence[15] = 100;
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_reading("{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_eik\":\"204123455\",\"iban\":"
                                        "\"BG31XMPL96611012345679\",\"net\":10,\"vat\":2,\"gross\":13,\"currency\":"
                                        "\"BGN\",\"payment_method\":\"bank_transfer\",\"needs_review\":[\"gross\",\"net\","
                                        "\"gross\"],\"confidence\":{\"net\":90,\"paid_on_document\":100,\"vat\":0}}",
                                        &request, none));
}

static void t_kind_flags_and_signed_amounts_are_read(ctest_t *test) {
    static const char *const none[ASK_BENCH_PARTS] = {NULL};
    invoices_submit_reading request = {.invoice = 1, .outcome = INVOICES_READ, .kind = INVOICES_KIND_CREDIT_NOTE,
                                       .net_cents = -100000000, .gross_cents = -5, .tax_day = 10957, .due_day = 47481,
                                       .method = INVOICES_METHOD_OTHER, .currency = 949,
                                       .flags = INVOICES_FLAG_PRINTED_PAID | INVOICES_FLAG_CLAUDE};
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_reading("{\"invoice_id\":1,\"outcome\":\"read\",\"net\":-1000000,\"gross\":-0.05,"
                                        "\"document_kind\":\"credit_note\",\"payment_method\":\"other\",\"currency\":"
                                        "\"TRY\",\"tax_event_date\":\"2000-01-01\",\"due_date\":\"2099-12-31\","
                                        "\"paid_on_document\":true,\"extractors\":\"local_and_claude\"}",
                                        &request, none));
    request = (invoices_submit_reading){.invoice = 1, .outcome = INVOICES_READ, .kind = INVOICES_KIND_INVOICE};
    CHECK(test, ask_bench_sends_reading("{\"invoice_id\":1,\"outcome\":\"read\",\"paid_on_document\":false}", &request,
                                        none));
    request = (invoices_submit_reading){.invoice = 1, .outcome = INVOICES_READ, .kind = INVOICES_KIND_PROFORMA};
    CHECK(test, ask_bench_sends_reading("{\"invoice_id\":1,\"outcome\":\"read\",\"document_kind\":\"proforma\"}", &request,
                                        none));
}

static void t_empty_values_clear_fields(ctest_t *test) {
    static const char *const none[3] = {NULL};
    invoices_correct request = {.invoice = 1, .fields = 0x2849, .method = INVOICES_METHOD_BANK};
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_correct("{\"invoice_id\":1,\"supplier_name\":\"\",\"iban\":\" \",\"issue_date\":\"\","
                                        "\"gross\":0,\"payment_method\":\"bank_transfer\"}",
                                        &request, none));
}

static void t_the_same_values_again_change_nothing(ctest_t *test) {
    static const char *const none[3] = {NULL};
    invoices_correct request = {.invoice = 1, .fields = 0x8800, .gross_cents = 4600, .flags = INVOICES_FLAG_PRINTED_PAID};
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_correct("{\"invoice_id\":1,\"gross\":46,\"paid_on_document\":true}", &request, none));
}

static void t_corrected_codes_and_words_are_normalised(ctest_t *test) {
    static const char *const texts[3] = {"Renamed Ltd", "N-7", "BG204123454"};
    invoices_correct request = {.invoice = 1, .fields = 0x5037, .kind = INVOICES_KIND_CREDIT_NOTE, .currency = 949};
    put_code(request.eik, &request.eik_len, "204123454");
    put_code(request.bic, &request.bic_len, "XMPLBGSF");
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_correct("{\"invoice_id\":1,\"supplier_eik\":\"204 123 454\",\"bic\":\"xmplbgsf\","
                                        "\"supplier_vat_number\":\"bg204123454\",\"supplier_name\":\"Renamed Ltd\","
                                        "\"invoice_number\":\"N-7\",\"document_kind\":\"credit_note\","
                                        "\"currency\":\"TRY\"}",
                                        &request, texts));
}

static void t_a_correction_clears_codes_and_dates(ctest_t *test) {
    static const char *const none[3] = {NULL};
    invoices_correct request = {.invoice = 1, .fields = 0x01BE};
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_correct("{\"invoice_id\":1,\"supplier_eik\":\"\",\"bic\":\"  \",\"iban\":\"\","
                                        "\"supplier_vat_number\":\"\",\"tax_event_date\":\"\",\"due_date\":\"\","
                                        "\"invoice_number\":\"\"}",
                                        &request, none));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_CORRECT, "{\"invoice_id\":1,\"due_date\":null}",
                                  "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"due_date\":\"\"}",
                                  "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."));
}

CTEST_SUITE("invoices_ask_values",
            {"codes_are_normalised_before_they_are_stored", t_codes_are_normalised_before_they_are_stored},
            {"each_outcome_is_recorded_with_its_word", t_each_outcome_is_recorded_with_its_word},
            {"review_flags_and_confidences_are_carried", t_review_flags_and_confidences_are_carried},
            {"kind_flags_and_signed_amounts_are_read", t_kind_flags_and_signed_amounts_are_read},
            {"empty_values_clear_fields", t_empty_values_clear_fields},
            {"the_same_values_again_change_nothing", t_the_same_values_again_change_nothing},
            {"corrected_codes_and_words_are_normalised", t_corrected_codes_and_words_are_normalised},
            {"a_correction_clears_codes_and_dates", t_a_correction_clears_codes_and_dates})
