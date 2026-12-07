#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/argtext/tests/kit.h"

enum { TEXT_READERS = 11, NUMBER_READERS = 2 };

static const kit_text_reader text_readers[TEXT_READERS] = {
    argtext_printable,    argtext_feedback_line, argtext_feedback_lines, argtext_bytes,
    argtext_person_name,  argtext_person_email,  argtext_position_name,  argtext_wallet_id,
    argtext_bank_ref,     argtext_language,      argtext_drive_id};
static const kit_number_reader number_readers[NUMBER_READERS] = {argtext_request_id, argtext_product_id};

static const args_field any_field = {.name = "v", .missing = "m", .wrong = "w", .bad = "b", .low = 0, .high = 100};

static const char passing_json[] = "{\"v\":\"7\",\"u\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}";

static args_reader *failed_reader(void) {
    args_reader *reader = argtext_kit_open(passing_json);
    args_fail(reader, "first");
    return reader;
}

static void t_every_reader_does_nothing_once_the_reader_failed(ctest_t *test) {
    static const args_field uuid_field = {.name = "u", .wrong = "w"};
    uint8_t uuid[ARGTEXT_UUID_BYTES] = {0};
    for (size_t index = 0; index < TEXT_READERS; index++) {
        core_str_t value = {"kept", 4};
        CHECK_EQ_U64(test, text_readers[index](failed_reader(), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_MEM(test, value.ptr, value.len, "kept", 4);
        CHECK_EQ_STR(test, kit_text(), "first");
    }
    for (size_t index = 0; index < NUMBER_READERS; index++) {
        uint64_t value = 5;
        CHECK_EQ_U64(test, number_readers[index](failed_reader(), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_U64(test, value, 5);
        CHECK_EQ_STR(test, kit_text(), "first");
    }
    CHECK_EQ_U64(test, argtext_uuid(failed_reader(), &uuid_field, uuid), ARGS_FAILED);
    CHECK_EQ_U64(test, uuid[0], 0);
    CHECK_EQ_STR(test, kit_text(), "first");
}

static void t_text_readers_fail_without_text_for_a_missing_pointer(ctest_t *test) {
    for (size_t index = 0; index < TEXT_READERS; index++) {
        core_str_t value = {NULL, 0};
        args_reader *reader = argtext_kit_open(passing_json);
        CHECK_EQ_U64(test, text_readers[index](reader, &any_field, NULL), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(kit_text(), "") == 0);
        reader = argtext_kit_open(passing_json);
        CHECK_EQ_U64(test, text_readers[index](reader, NULL, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(kit_text(), "") == 0);
        CHECK_EQ_U64(test, text_readers[index](NULL, &any_field, &value), ARGS_FAILED);
    }
}

static void t_number_and_uuid_readers_fail_without_text_for_a_missing_pointer(ctest_t *test) {
    for (size_t index = 0; index < NUMBER_READERS; index++) {
        uint64_t value = 0;
        args_reader *reader = argtext_kit_open(passing_json);
        CHECK_EQ_U64(test, number_readers[index](reader, &any_field, NULL), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(kit_text(), "") == 0);
        reader = argtext_kit_open(passing_json);
        CHECK_EQ_U64(test, number_readers[index](reader, NULL, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(kit_text(), "") == 0);
    }
    CHECK_EQ_U64(test, argtext_uuid(argtext_kit_open(passing_json), &any_field, NULL), ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), "");
}

static void t_a_passing_reader_writes_no_text(ctest_t *test) {
    static const args_field uuid_field = {.name = "u", .wrong = "w"};
    args_reader *reader = argtext_kit_open(passing_json);
    uint8_t uuid[ARGTEXT_UUID_BYTES] = {0};
    uint64_t number = 0;
    core_str_t value = {NULL, 0};
    CHECK_EQ_U64(test, argtext_printable(reader, &any_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_feedback_lines(reader, &any_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_bytes(reader, &any_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_person_name(reader, &any_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_position_name(reader, &any_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_wallet_id(reader, &any_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_bank_ref(reader, &any_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_request_id(reader, &any_field, &number), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_product_id(reader, &any_field, &number), ARGS_GIVEN);
    CHECK_EQ_U64(test, argtext_uuid(reader, &uuid_field, uuid), ARGS_GIVEN);
    CHECK(test, !args_failing(reader));
    CHECK_EQ_STR(test, kit_text(), "");
    CHECK_EQ_U64(test, argtext_language(reader, &any_field, &value), ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(), "b");
}

CTEST_SUITE("argtext_order",
            {"every_reader_does_nothing_once_the_reader_failed", t_every_reader_does_nothing_once_the_reader_failed},
            {"text_readers_fail_without_text_for_a_missing_pointer",
             t_text_readers_fail_without_text_for_a_missing_pointer},
            {"number_and_uuid_readers_fail_without_text_for_a_missing_pointer",
             t_number_and_uuid_readers_fail_without_text_for_a_missing_pointer},
            {"a_passing_reader_writes_no_text", t_a_passing_reader_writes_no_text})
