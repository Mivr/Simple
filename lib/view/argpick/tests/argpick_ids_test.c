#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char bank_text[] = "invoice_ids: give 1 to 16 different invoice ids.";
static const char lines_text[] = "line_ids: give at most 16 different ids.";
static const char review_text[] = "review: give at most 5 different figure names of a payments report.";
static const char needs_text[] = "needs_review: give an array of reading field names.";

static const args_field bank_field = {.name = "invoice_ids", .wrong = bank_text, .low = 1, .high = 999999999};
static const argpick_ids bank_ids = {.least = 1, .most = 16};
static const args_field lines_field = {.name = "line_ids", .wrong = lines_text, .low = 1, .high = 16384};
static const argpick_ids lines_ids = {.least = 0, .most = 16};

static const char *const reading_fields[] = {
    "supplier_name", "supplier_eik", "supplier_vat_number", "iban", "bic", "invoice_number", "issue_date",
    "tax_event_date", "due_date", "net", "vat", "gross", "currency", "payment_method", "document_kind",
    "paid_on_document"};
static const args_keys needs_words = {.names = reading_fields,
                                      .count = 16,
                                      .echo = ARGS_ECHO_QUESTION,
                                      .before = "needs_review: ",
                                      .after = " is not a reading field."};
static const argpick_list needs_list = {.words = &needs_words, .most = UINT32_MAX};
static const args_field needs_field = {.name = "needs_review", .wrong = needs_text};

static const char *const payment_words[] = {"cash", "card", "other", "total", "storno"};
static const args_keys review_words = {.names = payment_words, .count = 5};
static const argpick_list review_list = {.words = &review_words, .most = 5, .distinct = 1};
static const args_field review_field = {.name = "review", .wrong = review_text};

static void t_distinct_ids_take_one_to_sixteen_different_ids(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"invoice_ids\":[1,2,3]}", ARGS_GIVEN, "", "1,2,3"},
        {"{\"invoice_ids\":[999999999]}", ARGS_GIVEN, "", "999999999"},
        {"{\"invoice_ids\":[]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[0]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[1000000000]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[4294967297]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[1,1]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[2,1,2]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[1,\"2\"]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[1.0]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[-1]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":[[1]]}", ARGS_FAILED, bank_text, NULL},
        {"{\"invoice_ids\":\"1\"}", ARGS_FAILED, bank_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_IDS, {.ids = argpick_distinct_ids}, &bank_field, &bank_ids, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_distinct_ids_count_sixteen_passes_and_seventeen_fails(ctest_t *test) {
    kit_row row = {kit_long_json("{\"invoice_ids\":[", "1", 1, "]}"), ARGS_GIVEN, "", "1"};
    kit_table table = {KIT_IDS, {.ids = argpick_distinct_ids}, &bank_field, &bank_ids, &row, 1};
    row.json = "{\"invoice_ids\":[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16]}";
    row.value = "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16";
    CHECK_EQ_STR(test, kit_rows(&table), "");
    row = (kit_row){"{\"invoice_ids\":[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17]}", ARGS_FAILED, bank_text, NULL};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_distinct_ids_of_a_match_may_be_empty(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"line_ids\":[]}", ARGS_GIVEN, "", ""},
        {"{\"line_ids\":[16384]}", ARGS_GIVEN, "", "16384"},
        {"{\"line_ids\":[16385]}", ARGS_FAILED, lines_text, NULL},
    };
    kit_table table = {KIT_IDS, {.ids = argpick_distinct_ids}, &lines_field, &lines_ids, rows, 3};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_names_tell_an_unknown_name_and_allow_repeats(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"needs_review\":[\"iban\",\"net\"]}", ARGS_GIVEN, "", "3,9"},
        {"{\"needs_review\":[\"iban\",\"iban\"]}", ARGS_GIVEN, "", "3,3"},
        {"{\"needs_review\":[]}", ARGS_GIVEN, "", ""},
        {"{\"needs_review\":[\"path\"]}", ARGS_FAILED, "needs_review: path is not a reading field.", NULL},
        {"{\"needs_review\":[\"Iban\\n\"]}", ARGS_FAILED, "needs_review: Iban? is not a reading field.", NULL},
        {"{\"needs_review\":[1]}", ARGS_FAILED, needs_text, NULL},
        {"{\"needs_review\":[\"iban\",null]}", ARGS_FAILED, needs_text, NULL},
        {"{\"needs_review\":[\"path\",1]}", ARGS_FAILED, "needs_review: path is not a reading field.", NULL},
        {"{\"needs_review\":\"iban\"}", ARGS_FAILED, needs_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_LIST, {.list = argpick_names}, &needs_field, &needs_list, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_names_of_a_review_are_at_most_five_and_different(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"review\":[\"cash\",\"card\"]}", ARGS_GIVEN, "", "0,1"},
        {"{\"review\":[\"cash\",\"card\",\"other\",\"total\",\"storno\"]}", ARGS_GIVEN, "", "0,1,2,3,4"},
        {"{\"review\":[\"cash\",\"card\",\"other\",\"total\",\"storno\",\"cash\"]}", ARGS_FAILED, review_text, NULL},
        {"{\"review\":[\"cash\",\"cash\"]}", ARGS_FAILED, review_text, NULL},
        {"{\"review\":[\"rate_a\"]}", ARGS_FAILED, review_text, NULL},
        {"{\"review\":[1]}", ARGS_FAILED, review_text, NULL},
        {"{\"review\":[]}", ARGS_GIVEN, "", ""},
        {"{\"review\":{}}", ARGS_FAILED, review_text, NULL},
    };
    kit_table table = {KIT_LIST, {.list = argpick_names}, &review_field, &review_list, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

CTEST_SUITE("argpick_ids",
            {"distinct_ids_take_one_to_sixteen_different_ids", t_distinct_ids_take_one_to_sixteen_different_ids},
            {"distinct_ids_count_sixteen_passes_and_seventeen_fails",
             t_distinct_ids_count_sixteen_passes_and_seventeen_fails},
            {"distinct_ids_of_a_match_may_be_empty", t_distinct_ids_of_a_match_may_be_empty},
            {"names_tell_an_unknown_name_and_allow_repeats", t_names_tell_an_unknown_name_and_allow_repeats},
            {"names_of_a_review_are_at_most_five_and_different", t_names_of_a_review_are_at_most_five_and_different})
