#include "ctest/ctest.h"
#include "lib/view/argcode/argcode.h"
#include "lib/view/argcode/tests/kit.h"

static const char md5_invoices[] = "md5: give the file's MD5 checksum as 32 hexadecimal digits.";
static const char md5_books[] = "md5: give 32 hex digits.";
static const char vat_text[] =
    "supplier_vat_number: give 4 to 14 letters and digits starting with two letters, for example BG204123454.";
static const char bic_text[] = "bic: give 8 or 11 letters and digits starting with four letters.";
static const char serial_text[] = "serial: give 1 to 16 letters and digits.";
static const char memory_text[] = "fiscal_memory: give 1 to 16 letters and digits.";

static void t_md5_takes_32_hex_digits_of_either_case(ctest_t *test) {
    static const args_field field = {.name = "md5", .missing = "md5: required.", .wrong = md5_invoices};
    static const kit_row rows[] = {
        {"{\"md5\":\"d41d8cd98f00b204e9800998ecf8427e\"}", ARGS_GIVEN, "", "d41d8cd98f00b204e9800998ecf8427e"},
        {"{\"md5\":\"00112233445566778899AABBCCDDEEFF\"}", ARGS_GIVEN, "", "00112233445566778899AABBCCDDEEFF"},
        {"{\"md5\":\"aBcDeF0123456789aBcDeF0123456789\"}", ARGS_GIVEN, "", "aBcDeF0123456789aBcDeF0123456789"},
        {"{\"md5\":\"d41d8cd98f00b204e9800998ecf8427\"}", ARGS_FAILED, md5_invoices, NULL},
        {"{\"md5\":\"d41d8cd98f00b204e9800998ecf8427e0\"}", ARGS_FAILED, md5_invoices, NULL},
        {"{\"md5\":\"g41d8cd98f00b204e9800998ecf8427e\"}", ARGS_FAILED, md5_invoices, NULL},
        {"{\"md5\":\"d41d8cd98f00b204e9800998ecf8427 \"}", ARGS_FAILED, md5_invoices, NULL},
        {"{\"md5\":\" d41d8cd98f00b204e9800998ecf8427\"}", ARGS_FAILED, md5_invoices, NULL},
        {"{\"md5\":\"d41d8cd9-8f00b204e9800998ecf8427\"}", ARGS_FAILED, md5_invoices, NULL},
        {"{\"md5\":\"\"}", ARGS_FAILED, md5_invoices, NULL},
        {"{\"md5\":12345678901234567890123456789012}", ARGS_FAILED, md5_invoices, NULL},
        {"{}", ARGS_FAILED, "md5: required.", NULL},
    };
    static const kit_table table = {argcode_md5, &field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_md5_answers_the_books_text_with_the_books_field(ctest_t *test) {
    static const args_field field = {.name = "md5", .wrong = md5_books};
    static const kit_row rows[] = {
        {"{\"md5\":\"0123456789abcdef0123456789ABCDEF\"}", ARGS_GIVEN, "", "0123456789abcdef0123456789ABCDEF"},
        {"{\"md5\":\"0123456789abcdef\"}", ARGS_FAILED, md5_books, NULL},
        {"{\"md5\":true}", ARGS_FAILED, md5_books, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    static const kit_table table = {argcode_md5, &field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_vat_takes_4_to_14_starting_with_two_letters(ctest_t *test) {
    static const args_field field = {.name = "supplier_vat_number", .wrong = vat_text, .low = 1};
    static const kit_row rows[] = {
        {"{\"supplier_vat_number\":\"XY12\"}", ARGS_GIVEN, "", "XY12"},
        {"{\"supplier_vat_number\":\"xy 12\"}", ARGS_GIVEN, "", "XY12"},
        {"{\"supplier_vat_number\":\"QZ123456789012\"}", ARGS_GIVEN, "", "QZ123456789012"},
        {"{\"supplier_vat_number\":\"XYABC\"}", ARGS_GIVEN, "", "XYABC"},
        {"{\"supplier_vat_number\":\"XY1\"}", ARGS_FAILED, vat_text, NULL},
        {"{\"supplier_vat_number\":\"QZ1234567890123\"}", ARGS_FAILED, vat_text, NULL},
        {"{\"supplier_vat_number\":\"X123\"}", ARGS_FAILED, vat_text, NULL},
        {"{\"supplier_vat_number\":\"1Y23\"}", ARGS_FAILED, vat_text, NULL},
        {"{\"supplier_vat_number\":\"XY12-3\"}", ARGS_FAILED, vat_text, NULL},
        {"{\"supplier_vat_number\":\"\"}", ARGS_FAILED, vat_text, NULL},
        {"{\"supplier_vat_number\":1234}", ARGS_FAILED, vat_text, NULL},
    };
    static const kit_table table = {argcode_vat, &field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_bic_takes_8_or_11_starting_with_four_letters(ctest_t *test) {
    static const args_field field = {.name = "bic", .wrong = bic_text, .low = 1};
    static const kit_row rows[] = {
        {"{\"bic\":\"QWERZZ1A\"}", ARGS_GIVEN, "", "QWERZZ1A"},
        {"{\"bic\":\"abcd xy 12 345\"}", ARGS_GIVEN, "", "ABCDXY12345"},
        {"{\"bic\":\"ABCD1234\"}", ARGS_GIVEN, "", "ABCD1234"},
        {"{\"bic\":\"ABC11234\"}", ARGS_FAILED, bic_text, NULL},
        {"{\"bic\":\"QWERZZ1\"}", ARGS_FAILED, bic_text, NULL},
        {"{\"bic\":\"QWERZZ1AB\"}", ARGS_FAILED, bic_text, NULL},
        {"{\"bic\":\"QWERZZ1AB1\"}", ARGS_FAILED, bic_text, NULL},
        {"{\"bic\":\"QWERZZ1AB123\"}", ARGS_FAILED, bic_text, NULL},
        {"{\"bic\":\"QWERZZ.A\"}", ARGS_FAILED, bic_text, NULL},
        {"{\"bic\":\"\"}", ARGS_FAILED, bic_text, NULL},
        {"{\"bic\":null}", ARGS_FAILED, bic_text, NULL},
    };
    static const kit_table table = {argcode_bic, &field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_vat_and_bic_with_low_0_take_an_empty_code_as_a_clear(ctest_t *test) {
    static const args_field vat_field = {.name = "supplier_vat_number", .wrong = vat_text};
    static const args_field bic_field = {.name = "bic", .wrong = bic_text};
    static const kit_row vat_rows[] = {{"{\"supplier_vat_number\":\" \"}", ARGS_GIVEN, "", ""},
                                       {"{\"supplier_vat_number\":\"X\"}", ARGS_FAILED, vat_text, NULL}};
    static const kit_row bic_rows[] = {{"{\"bic\":\"\"}", ARGS_GIVEN, "", ""}, {"{\"bic\":\"-\"}", ARGS_FAILED, bic_text, NULL}};
    static const kit_table vat_table = {argcode_vat, &vat_field, vat_rows, 2};
    static const kit_table bic_table = {argcode_bic, &bic_field, bic_rows, 2};
    CHECK_EQ_STR(test, argcode_kit_rows(&vat_table), "");
    CHECK_EQ_STR(test, argcode_kit_rows(&bic_table), "");
}

static void t_device_code_takes_1_to_16_letters_and_digits_upper_cased(ctest_t *test) {
    static const args_field field = {.name = "serial", .missing = "serial: required.", .wrong = serial_text, .low = 1};
    static const kit_row rows[] = {
        {"{\"serial\":\"dt000123\"}", ARGS_GIVEN, "", "DT000123"},
        {"{\"serial\":\"DT000123\"}", ARGS_GIVEN, "", "DT000123"},
        {"{\"serial\":\"7\"}", ARGS_GIVEN, "", "7"},
        {"{\"serial\":\"ab12CD34ef56GH78\"}", ARGS_GIVEN, "", "AB12CD34EF56GH78"},
        {"{\"serial\":\"ab12CD34ef56GH789\"}", ARGS_FAILED, serial_text, NULL},
        {"{\"serial\":\"DT 000123\"}", ARGS_FAILED, serial_text, NULL},
        {"{\"serial\":\" DT000123\"}", ARGS_FAILED, serial_text, NULL},
        {"{\"serial\":\"DT-000123\"}", ARGS_FAILED, serial_text, NULL},
        {"{\"serial\":\"DT\\u00e9\"}", ARGS_FAILED, serial_text, NULL},
        {"{\"serial\":\"\"}", ARGS_FAILED, serial_text, NULL},
        {"{\"serial\":123}", ARGS_FAILED, serial_text, NULL},
        {"{}", ARGS_FAILED, "serial: required.", NULL},
    };
    static const kit_table table = {argcode_device_code, &field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

static void t_device_code_with_low_0_takes_an_empty_fiscal_memory(ctest_t *test) {
    static const args_field field = {.name = "fiscal_memory", .wrong = memory_text};
    static const kit_row rows[] = {
        {"{\"fiscal_memory\":\"\"}", ARGS_GIVEN, "", ""},
        {"{\"fiscal_memory\":\"fm01\"}", ARGS_GIVEN, "", "FM01"},
        {"{\"fiscal_memory\":\" \"}", ARGS_FAILED, memory_text, NULL},
        {"{\"fiscal_memory\":\"12345678901234567\"}", ARGS_FAILED, memory_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    static const kit_table table = {argcode_device_code, &field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argcode_kit_rows(&table), "");
}

CTEST_SUITE("argcode_codes", {"md5_takes_32_hex_digits_of_either_case", t_md5_takes_32_hex_digits_of_either_case},
            {"md5_answers_the_books_text_with_the_books_field", t_md5_answers_the_books_text_with_the_books_field},
            {"vat_takes_4_to_14_starting_with_two_letters", t_vat_takes_4_to_14_starting_with_two_letters},
            {"bic_takes_8_or_11_starting_with_four_letters", t_bic_takes_8_or_11_starting_with_four_letters},
            {"vat_and_bic_with_low_0_take_an_empty_code_as_a_clear",
             t_vat_and_bic_with_low_0_take_an_empty_code_as_a_clear},
            {"device_code_takes_1_to_16_letters_and_digits_upper_cased",
             t_device_code_takes_1_to_16_letters_and_digits_upper_cased},
            {"device_code_with_low_0_takes_an_empty_fiscal_memory", t_device_code_with_low_0_takes_an_empty_fiscal_memory})
