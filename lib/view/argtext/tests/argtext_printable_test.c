#include "ctest/ctest.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/argtext/tests/kit.h"

static const char reason_text[] = "reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 "
                                  "Latin letters).";
static const char word_text[] = "supplier: give at most 120 bytes.";

static const args_field reason_field = {.name = "reason", .missing = "reason: required.", .wrong = reason_text,
                                        .low = 1, .high = 140};
static const args_field word_field = {.name = "supplier", .wrong = word_text, .low = 0, .high = 120};
static const args_field table_field = {.name = "table", .missing = "table: 1 to 16 bytes",
                                       .wrong = "table: 1 to 16 bytes", .low = 1, .high = 16};
static const args_field notes_field = {.name = "notes", .wrong = "notes: at most 1024 bytes", .low = 0, .high = 1024};

static void t_printable_takes_utf8_text_untrimmed(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"reason\":\" Rent for June \"}", ARGS_GIVEN, "", " Rent for June ", 0},
        {"{\"reason\":\"\xd0\x9d\xd0\xb0\xd0\xb5\xd0\xbc \xf0\x9f\x98\x80\"}", ARGS_GIVEN, "",
         "\xd0\x9d\xd0\xb0\xd0\xb5\xd0\xbc \xf0\x9f\x98\x80", 0},
        {"{\"reason\":\"a\\u00e9~\"}", ARGS_GIVEN, "", "a\xc3\xa9~", 0},
        {"{}", ARGS_FAILED, "reason: required.", NULL, 0},
    };
    static const kit_table table = {argtext_printable, &reason_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_printable_refuses_control_bytes_and_delete(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"reason\":\"a\\nb\"}", ARGS_FAILED, reason_text, NULL, 0},
        {"{\"reason\":\"a\\tb\"}", ARGS_FAILED, reason_text, NULL, 0},
        {"{\"reason\":\"a\\rb\"}", ARGS_FAILED, reason_text, NULL, 0},
        {"{\"reason\":\"a\\u0000\"}", ARGS_FAILED, reason_text, NULL, 0},
        {"{\"reason\":\"\\u001f\"}", ARGS_FAILED, reason_text, NULL, 0},
        {"{\"reason\":\"a\\u007f\"}", ARGS_FAILED, reason_text, NULL, 0},
        {"{\"reason\":\"a\\u0080\"}", ARGS_GIVEN, "", "a\xc2\x80", 0},
        {"{\"reason\":7}", ARGS_FAILED, reason_text, NULL, 0},
        {"{\"reason\":null}", ARGS_FAILED, reason_text, NULL, 0},
    };
    static const kit_table table = {argtext_printable, &reason_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_printable_bounds_come_from_the_field(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"reason\":\"\"}", ARGS_FAILED, reason_text, NULL, 0},
        {"{\"supplier\":\"\"}", ARGS_GIVEN, "", "", 0},
        {"{}", ARGS_ABSENT, "", NULL, 0},
    };
    static const kit_table table = {argtext_printable, &word_field, rows + 1, 2};
    static const kit_table reason_table = {argtext_printable, &reason_field, rows, 1};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
    CHECK_EQ_STR(test, argtext_kit_rows(&reason_table), "");
    CHECK(test, argtext_printable(argtext_kit_open(kit_filled("reason", 'x', 140)), &reason_field,
                                  &(core_str_t){NULL, 0}) == ARGS_GIVEN);
    CHECK(test, argtext_printable(argtext_kit_open(kit_filled("reason", 'x', 141)), &reason_field,
                                  &(core_str_t){NULL, 0}) == ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), reason_text);
    CHECK(test, argtext_printable(argtext_kit_open(kit_filled("supplier", 'x', 121)), &word_field,
                                  &(core_str_t){NULL, 0}) == ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), word_text);
}

static void t_bytes_counts_raw_bytes_and_keeps_control(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"table\":\"T1\\n\\u0000\"}", ARGS_GIVEN, "", "T1\n\0", 4},
        {"{\"table\":\"\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\"}", ARGS_GIVEN, "",
         "\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94", 0},
        {"{\"table\":\"\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94\xd0\x94x\"}", ARGS_FAILED,
         "table: 1 to 16 bytes", NULL, 0},
        {"{\"table\":\" \"}", ARGS_GIVEN, "", " ", 0},
        {"{\"table\":\"\"}", ARGS_FAILED, "table: 1 to 16 bytes", NULL, 0},
        {"{\"table\":4}", ARGS_FAILED, "table: 1 to 16 bytes", NULL, 0},
        {"{}", ARGS_FAILED, "table: 1 to 16 bytes", NULL, 0},
    };
    static const kit_table table = {argtext_bytes, &table_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_bytes_and_printable_differ_on_control_bytes(ctest_t *test) {
    static const kit_row bytes_rows[] = {{"{\"notes\":\"line one\\nline two\\u007f\"}", ARGS_GIVEN, "",
                                          "line one\nline two\x7f", 0},
                                         {"{\"notes\":\"\"}", ARGS_GIVEN, "", "", 0}};
    static const args_field printable_notes = {.name = "notes", .wrong = "notes: printable", .high = 1024};
    static const kit_row printable_rows[] = {
        {"{\"notes\":\"line one\\nline two\\u007f\"}", ARGS_FAILED, "notes: printable", NULL, 0}};
    static const kit_table bytes_table = {argtext_bytes, &notes_field, bytes_rows, 2};
    static const kit_table printable_table = {argtext_printable, &printable_notes, printable_rows, 1};
    CHECK_EQ_STR(test, argtext_kit_rows(&bytes_table), "");
    CHECK_EQ_STR(test, argtext_kit_rows(&printable_table), "");
    CHECK(test, argtext_bytes(argtext_kit_open(kit_filled("notes", 'n', 1025)), &notes_field,
                              &(core_str_t){NULL, 0}) == ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), "notes: at most 1024 bytes");
}

CTEST_SUITE("argtext_printable", {"printable_takes_utf8_text_untrimmed", t_printable_takes_utf8_text_untrimmed},
            {"printable_refuses_control_bytes_and_delete", t_printable_refuses_control_bytes_and_delete},
            {"printable_bounds_come_from_the_field", t_printable_bounds_come_from_the_field},
            {"bytes_counts_raw_bytes_and_keeps_control", t_bytes_counts_raw_bytes_and_keeps_control},
            {"bytes_and_printable_differ_on_control_bytes", t_bytes_and_printable_differ_on_control_bytes})
