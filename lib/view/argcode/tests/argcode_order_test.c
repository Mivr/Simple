#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argcode/argcode.h"
#include "lib/view/argcode/tests/kit.h"

enum { READERS = 12 };

static const kit_reader readers[READERS] = {
    argcode_iban_checked, argcode_iban_shape, argcode_compact_account, argcode_md5,
    argcode_eik_shape,    argcode_eik_checked, argcode_vat,            argcode_bic,
    argcode_device_code,  argcode_account_label, argcode_device_label, argcode_currency};

static const char *const passing_json[READERS] = {
    "{\"v\":\"DE89370400440532013000\"}", "{\"v\":\"DE89370400440532013000\"}", "{\"v\":\"DE89370400440532013000\"}",
    "{\"v\":\"d41d8cd98f00b204e9800998ecf8427e\"}", "{\"v\":\"526018156\"}", "{\"v\":\"526018156\"}",
    "{\"v\":\"XY12\"}", "{\"v\":\"QWERZZ1A\"}", "{\"v\":\"DT1\"}", "{\"v\":\"main\"}", "{\"v\":\"bar\"}",
    "{\"v\":\"EUR\"}"};

static const args_field any_field = {.name = "v", .missing = "m", .wrong = "w", .bad = "b", .low = 1, .high = 34};

static void t_every_reader_does_nothing_once_the_reader_failed(ctest_t *test) {
    for (size_t index = 0; index < READERS; index++) {
        core_str_t value = {"kept", 4};
        args_reader *reader = argcode_kit_open(passing_json[index]);
        args_fail(reader, "first");
        CHECK_EQ_U64(test, readers[index](reader, &any_field, &value), ARGS_FAILED);
        CHECK_EQ_MEM(test, value.ptr, value.len, "kept", 4);
        CHECK_EQ_STR(test, argcode_kit_text(), "first");
    }
}

static void t_every_reader_passes_its_value_and_writes_no_text(ctest_t *test) {
    for (size_t index = 0; index < READERS; index++) {
        core_str_t value = {NULL, 0};
        args_reader *reader = argcode_kit_open(passing_json[index]);
        CHECK_EQ_U64(test, readers[index](reader, &any_field, &value), ARGS_GIVEN);
        CHECK(test, !args_failing(reader) && value.ptr != NULL && value.len > 0);
        CHECK_EQ_STR(test, argcode_kit_text(), "");
    }
}

static void t_every_reader_fails_without_text_for_a_missing_pointer(ctest_t *test) {
    static const args_field no_name = {.name = NULL, .wrong = "w"};
    for (size_t index = 0; index < READERS; index++) {
        core_str_t value = {NULL, 0};
        args_reader *reader = argcode_kit_open(passing_json[index]);
        CHECK_EQ_U64(test, readers[index](reader, &any_field, NULL), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(argcode_kit_text(), "") == 0);
        reader = argcode_kit_open(passing_json[index]);
        CHECK_EQ_U64(test, readers[index](reader, NULL, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(argcode_kit_text(), "") == 0);
        reader = argcode_kit_open(passing_json[index]);
        CHECK_EQ_U64(test, readers[index](reader, &no_name, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(argcode_kit_text(), "") == 0);
        CHECK_EQ_U64(test, readers[index](NULL, &any_field, &value), ARGS_FAILED);
    }
}

static void t_every_reader_answers_missing_wrong_and_bad_from_the_field(ctest_t *test) {
    for (size_t index = 0; index < READERS; index++) {
        core_str_t value = {NULL, 0};
        CHECK_EQ_U64(test, readers[index](argcode_kit_open("{}"), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_STR(test, argcode_kit_text(), "m");
        CHECK_EQ_U64(test, readers[index](argcode_kit_open("{\"v\":7}"), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_STR(test, argcode_kit_text(), "w");
        CHECK_EQ_U64(test, readers[index](argcode_kit_open("{\"v\":\"#\"}"), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_STR(test, argcode_kit_text(), "b");
        CHECK(test, value.ptr == NULL);
    }
}

static void t_an_absent_optional_member_leaves_the_value(ctest_t *test) {
    static const args_field optional = {.name = "v", .wrong = "w", .low = 1, .high = 34};
    for (size_t index = 0; index < READERS; index++) {
        core_str_t value = {"kept", 4};
        args_reader *reader = argcode_kit_open("{\"other\":1}");
        CHECK_EQ_U64(test, readers[index](reader, &optional, &value), ARGS_ABSENT);
        CHECK_EQ_MEM(test, value.ptr, value.len, "kept", 4);
        CHECK(test, !args_failing(reader) && strcmp(argcode_kit_text(), "") == 0);
    }
}

CTEST_SUITE("argcode_order",
            {"every_reader_does_nothing_once_the_reader_failed", t_every_reader_does_nothing_once_the_reader_failed},
            {"every_reader_passes_its_value_and_writes_no_text", t_every_reader_passes_its_value_and_writes_no_text},
            {"every_reader_fails_without_text_for_a_missing_pointer",
             t_every_reader_fails_without_text_for_a_missing_pointer},
            {"every_reader_answers_missing_wrong_and_bad_from_the_field",
             t_every_reader_answers_missing_wrong_and_bad_from_the_field},
            {"an_absent_optional_member_leaves_the_value", t_an_absent_optional_member_leaves_the_value})
