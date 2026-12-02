#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char pieces_text[] = "pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a "
                                  "whole number of pieces from 0 to 9999.";
static const char *const denominations[] = {"500", "200", "100", "50", "20", "10", "5", "2", "1"};
static const args_keys pieces_keys = {.names = denominations, .count = 9};
static const argpick_map pieces_map = {.keys = &pieces_keys};
static const args_field pieces_field = {.name = "pieces", .wrong = pieces_text, .low = 0, .high = 9999};

static const char amounts_text[] =
    "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, "
    "invoice:<id>, request:<id> or reason.";
static const char *const amount_words[] = {"reason", "line:", "cash:", "invoice:", "request:"};
static const args_keys amount_keys = {.names = amount_words, .count = 5};
static const argpick_map amounts_map = {.keys = &amount_keys};
static const args_field amounts_field = {.name = "amounts", .wrong = amounts_text, .low = 1, .high = 100000000};

static const char confidence_text[] = "confidence: give an object from reading field names to whole numbers from 0 to 100.";
static const char *const reading_fields[] = {
    "supplier_name", "supplier_eik", "supplier_vat_number", "iban", "bic", "invoice_number", "issue_date",
    "tax_event_date", "due_date", "net", "vat", "gross", "currency", "payment_method", "document_kind",
    "paid_on_document"};
static const args_keys confidence_keys = {.names = reading_fields,
                                          .count = 16,
                                          .echo = ARGS_ECHO_QUESTION,
                                          .before = "confidence: ",
                                          .after = " is not a reading field."};
static const argpick_map confidence_map = {.keys = &confidence_keys};
static const args_field confidence_field = {.name = "confidence", .wrong = confidence_text, .low = 0, .high = 100};

static void t_pieces_map_denominations_to_whole_counts(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"pieces\":{\"500\":2,\"1\":9999}}", ARGS_GIVEN, "", "500@0=2;1@8=9999"},
        {"{\"pieces\":{\"1\":1,\"500\":0}}", ARGS_GIVEN, "", "1@8=1;500@0=0"},
        {"{\"pieces\":{}}", ARGS_GIVEN, "", ""},
        {"{\"pieces\":{\"05\":1}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":{\"3\":1}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":{\"1000\":1}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":{\"\":1}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":{\"500\":10000}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":{\"500\":-1}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":{\"500\":1.0}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":{\"500\":\"1\"}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":{\"500\":null}}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":[1]}", ARGS_FAILED, pieces_text, NULL},
        {"{\"pieces\":null}", ARGS_FAILED, pieces_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_MAP, {.map = argpick_pieces}, &pieces_field, &pieces_map, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_amounts_map_item_keys_to_cents_above_zero(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"amounts\":{\"line:7\":12.5,\"reason\":0.01,\"request:999999999\":1000000}}", ARGS_GIVEN, "",
         "line:7@1#7=1250;reason@0=1;request:999999999@4#999999999=100000000"},
        {"{\"amounts\":{\"cash:12\":3,\"invoice:1\":999999999.99}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"cash:12\":3,\"invoice:1\":7.07}}", ARGS_GIVEN, "", "cash:12@2#12=300;invoice:1@3#1=707"},
        {"{\"amounts\":{}}", ARGS_GIVEN, "", ""},
        {"{\"amounts\":{\"line:0\":1}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:07\":1}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:\":1}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:1234567890\":1}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:7a\":1}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"Line:7\":1}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"reason:1\":1}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:7\":0}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:7\":-0}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:7\":-1}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:7\":1000000.01}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:7\":1.234}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:7\":1e2}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":{\"line:7\":\"5\"}}", ARGS_FAILED, amounts_text, NULL},
        {"{\"amounts\":[]}", ARGS_FAILED, amounts_text, NULL},
    };
    kit_table table = {KIT_MAP, {.map = argpick_amounts}, &amounts_field, &amounts_map, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_confidence_names_an_unknown_key_and_refuses_bad_values(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"confidence\":{\"iban\":100,\"net\":0}}", ARGS_GIVEN, "", "iban@3=100;net@9=0"},
        {"{\"confidence\":{\"paid_on_document\":7}}", ARGS_GIVEN, "", "paid_on_document@15=7"},
        {"{\"confidence\":{\"path\":5}}", ARGS_FAILED, "confidence: path is not a reading field.", NULL},
        {"{\"confidence\":{\"a\\u0001b\\u007f\":5}}", ARGS_FAILED, "confidence: a?b? is not a reading field.", NULL},
        {"{\"confidence\":{\"\":5}}", ARGS_FAILED, "confidence:  is not a reading field.", NULL},
        {"{\"confidence\":{\"x\":\"bad\"}}", ARGS_FAILED, "confidence: x is not a reading field.", NULL},
        {"{\"confidence\":{\"iban\":101,\"x\":1}}", ARGS_FAILED, confidence_text, NULL},
        {"{\"confidence\":{\"iban\":\"5\"}}", ARGS_FAILED, confidence_text, NULL},
        {"{\"confidence\":{\"iban\":5.0}}", ARGS_FAILED, confidence_text, NULL},
        {"{\"confidence\":3}", ARGS_FAILED, confidence_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_MAP, {.map = argpick_confidence}, &confidence_field, &confidence_map, rows,
                       sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

CTEST_SUITE("argpick_maps",
            {"pieces_map_denominations_to_whole_counts", t_pieces_map_denominations_to_whole_counts},
            {"amounts_map_item_keys_to_cents_above_zero", t_amounts_map_item_keys_to_cents_above_zero},
            {"confidence_names_an_unknown_key_and_refuses_bad_values",
             t_confidence_names_an_unknown_key_and_refuses_bad_values})
