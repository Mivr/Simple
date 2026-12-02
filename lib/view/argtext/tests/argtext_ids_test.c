#include "ctest/ctest.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/argtext/tests/kit.h"

static const char request_bad[] = "id must be a request id such as R-12";
static const char product_bad[] = "product_id must be an id from list_products, for example 17 or new-231";

static const args_field request_field = {.name = "id", .missing = "id is required", .wrong = request_bad};
static const args_field product_field = {.name = "product_id", .missing = "product_id is required",
                                         .wrong = product_bad};
static const args_field split_field = {.name = "id", .wrong = "id: wrong type", .bad = "id: bad value"};

static void t_request_id_reads_trimmed_text_and_whole_numbers(ctest_t *test) {
    static const kit_number_row rows[] = {
        {"{\"id\":\"R-12\"}", ARGS_GIVEN, "", 12},
        {"{\"id\":\"r-12\"}", ARGS_GIVEN, "", 12},
        {"{\"id\":\" \\tR-0012\\n\"}", ARGS_GIVEN, "", 12},
        {"{\"id\":\"12\"}", ARGS_GIVEN, "", 12},
        {"{\"id\":\"R-4294967295\"}", ARGS_GIVEN, "", 4294967295u},
        {"{\"id\":\"000000000000000000000000001\"}", ARGS_GIVEN, "", 1},
        {"{\"id\":12}", ARGS_GIVEN, "", 12},
        {"{\"id\":4294967295}", ARGS_GIVEN, "", 4294967295u},
        {"{}", ARGS_FAILED, "id is required", 0},
    };
    static const kit_number_table table = {argtext_request_id, &request_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_number_rows(&table), "");
}

static void t_request_id_refuses_other_texts_and_numbers(ctest_t *test) {
    static const kit_number_row rows[] = {
        {"{\"id\":\"R-\"}", ARGS_FAILED, request_bad, 0},          {"{\"id\":\"R-0\"}", ARGS_FAILED, request_bad, 0},
        {"{\"id\":\"R-4294967296\"}", ARGS_FAILED, request_bad, 0}, {"{\"id\":\"R- 1\"}", ARGS_FAILED, request_bad, 0},
        {"{\"id\":\"X-1\"}", ARGS_FAILED, request_bad, 0},         {"{\"id\":\"R1\"}", ARGS_FAILED, request_bad, 0},
        {"{\"id\":\"-1\"}", ARGS_FAILED, request_bad, 0},          {"{\"id\":\"R-R-1\"}", ARGS_FAILED, request_bad, 0},
        {"{\"id\":\"\"}", ARGS_FAILED, request_bad, 0},            {"{\"id\":0}", ARGS_FAILED, request_bad, 0},
        {"{\"id\":-1}", ARGS_FAILED, request_bad, 0},              {"{\"id\":1.0}", ARGS_FAILED, request_bad, 0},
        {"{\"id\":4294967296}", ARGS_FAILED, request_bad, 0},      {"{\"id\":true}", ARGS_FAILED, request_bad, 0},
        {"{\"id\":null}", ARGS_FAILED, request_bad, 0},
    };
    static const kit_number_table table = {argtext_request_id, &request_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_number_rows(&table), "");
}

static void t_product_id_marks_new_keys(ctest_t *test) {
    static const kit_number_row rows[] = {
        {"{\"product_id\":\"17\"}", ARGS_GIVEN, "", 17},
        {"{\"product_id\":17}", ARGS_GIVEN, "", 17},
        {"{\"product_id\":\"new-231\"}", ARGS_GIVEN, "", ARGTEXT_PRODUCT_KEY + 231},
        {"{\"product_id\":\"new-4294967295\"}", ARGS_GIVEN, "", ARGTEXT_PRODUCT_KEY + 4294967295u},
        {"{\"product_id\":\"4294967295\"}", ARGS_GIVEN, "", 4294967295u},
        {"{}", ARGS_FAILED, "product_id is required", 0},
    };
    static const kit_number_table table = {argtext_product_id, &product_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_number_rows(&table), "");
}

static void t_product_id_refuses_zeros_spaces_and_other_prefixes(ctest_t *test) {
    static const kit_number_row rows[] = {
        {"{\"product_id\":\"017\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":\"new-017\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":\"0\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":\"new-0\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":\"new-\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":\"New-1\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":\" 17\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":\"4294967296\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":\"10000000000\"}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":0}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":-0}", ARGS_FAILED, product_bad, 0},
        {"{\"product_id\":[17]}", ARGS_FAILED, product_bad, 0},
    };
    static const kit_number_table table = {argtext_product_id, &product_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_number_rows(&table), "");
}

static void t_request_and_product_ids_differ_on_the_same_text(ctest_t *test) {
    static const kit_number_row request_rows[] = {{"{\"id\":\" 17\"}", ARGS_GIVEN, "", 17},
                                                  {"{\"id\":\"0017\"}", ARGS_GIVEN, "", 17},
                                                  {"{\"id\":\"new-17\"}", ARGS_FAILED, request_bad, 0}};
    static const kit_number_row product_rows[] = {{"{\"id\":\" 17\"}", ARGS_FAILED, product_bad, 0},
                                                  {"{\"id\":\"0017\"}", ARGS_FAILED, product_bad, 0},
                                                  {"{\"id\":\"R-17\"}", ARGS_FAILED, product_bad, 0}};
    static const args_field product_named_id = {.name = "id", .wrong = product_bad};
    static const kit_number_table request_table = {argtext_request_id, &request_field, request_rows, 3};
    static const kit_number_table product_table = {argtext_product_id, &product_named_id, product_rows, 3};
    CHECK_EQ_STR(test, kit_number_rows(&request_table), "");
    CHECK_EQ_STR(test, kit_number_rows(&product_table), "");
}

static void t_two_types_use_wrong_for_a_type_and_bad_for_a_value(ctest_t *test) {
    static const kit_number_row rows[] = {
        {"{\"id\":false}", ARGS_FAILED, "id: wrong type", 0},
        {"{\"id\":{}}", ARGS_FAILED, "id: wrong type", 0},
        {"{\"id\":\"R-x\"}", ARGS_FAILED, "id: bad value", 0},
        {"{\"id\":2.5}", ARGS_FAILED, "id: bad value", 0},
        {"{}", ARGS_ABSENT, "", 0},
    };
    static const kit_number_table request_table = {argtext_request_id, &split_field, rows, sizeof rows / sizeof rows[0]};
    static const kit_number_table product_table = {argtext_product_id, &split_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_number_rows(&request_table), "");
    CHECK_EQ_STR(test, kit_number_rows(&product_table), "");
}

CTEST_SUITE("argtext_ids",
            {"request_id_reads_trimmed_text_and_whole_numbers", t_request_id_reads_trimmed_text_and_whole_numbers},
            {"request_id_refuses_other_texts_and_numbers", t_request_id_refuses_other_texts_and_numbers},
            {"product_id_marks_new_keys", t_product_id_marks_new_keys},
            {"product_id_refuses_zeros_spaces_and_other_prefixes", t_product_id_refuses_zeros_spaces_and_other_prefixes},
            {"request_and_product_ids_differ_on_the_same_text", t_request_and_product_ids_differ_on_the_same_text},
            {"two_types_use_wrong_for_a_type_and_bad_for_a_value", t_two_types_use_wrong_for_a_type_and_bad_for_a_value})
