#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/argtext/tests/kit.h"

static const char reservation_text[] = "reservation_id: expected a UUID such as 2b7e1516-28ae-4d2a-9f15-88094f3c4a01";

static const args_field reservation_field = {.name = "reservation_id", .missing = reservation_text,
                                             .wrong = reservation_text};
static const args_field money_event_field = {.name = "event_id", .wrong = "event_id: not a UUID."};
static const args_field shifts_series_field = {.name = "series_id", .missing = "series_id must be a UUID",
                                               .wrong = "series_id must be a UUID"};

static const uint8_t untouched[ARGTEXT_UUID_BYTES] = {7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7};

static const char *uuid_answer(const char *json, const args_field *field, uint8_t value[ARGTEXT_UUID_BYTES]) {
    args_reader *reader = argtext_kit_open(json);
    memcpy(value, untouched, ARGTEXT_UUID_BYTES);
    if (reader == NULL) return "kit: the arguments did not open";
    if ((argtext_uuid(reader, field, value) == ARGS_FAILED) != args_failing(reader)) return "kit: result disagrees";
    return kit_text();
}

static void t_uuid_reads_either_case_into_sixteen_bytes(ctest_t *test) {
    static const uint8_t expected[ARGTEXT_UUID_BYTES] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0x4d, 0x2a,
                                                         0x9f, 0x15, 0x88, 0x09, 0x4f, 0x3c, 0x4a, 0x01};
    uint8_t value[ARGTEXT_UUID_BYTES];
    CHECK_EQ_STR(test, uuid_answer("{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"}", &reservation_field,
                                   value), "");
    CHECK_EQ_MEM(test, value, sizeof value, expected, sizeof expected);
    CHECK_EQ_STR(test, uuid_answer("{\"reservation_id\":\"2B7E1516-28AE-4D2A-9F15-88094F3C4A01\"}", &reservation_field,
                                   value), "");
    CHECK_EQ_MEM(test, value, sizeof value, expected, sizeof expected);
    CHECK_EQ_STR(test, uuid_answer("{\"event_id\":\"2b7E1516-28aE-4D2a-9f15-88094F3c4A01\"}", &money_event_field,
                                   value), "");
    CHECK_EQ_MEM(test, value, sizeof value, expected, sizeof expected);
}

static void t_uuid_refuses_any_other_shape_untrimmed(ctest_t *test) {
    static const char *const refused[] = {
        "{\"reservation_id\":\" 2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01 \"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a0\"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a011\"}",
        "{\"reservation_id\":\"2b7e151628ae4d2a9f1588094f3c4a01\"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15_88094f3c4a01\"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f1-588094f3c4a01\"}",
        "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a0g\"}",
        "{\"reservation_id\":\"{b7e1516-28ae-4d2a-9f15-88094f3c4a01\"}",
        "{\"reservation_id\":\"\"}",
        "{\"reservation_id\":12}",
        "{\"reservation_id\":null}",
        "{}",
    };
    uint8_t value[ARGTEXT_UUID_BYTES];
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_STR(test, uuid_answer(refused[index], &reservation_field, value), reservation_text);
        CHECK_EQ_MEM(test, value, sizeof value, untouched, sizeof untouched);
    }
}

static void t_uuid_texts_per_caller(ctest_t *test) {
    uint8_t value[ARGTEXT_UUID_BYTES];
    CHECK_EQ_STR(test, uuid_answer("{\"event_id\":true}", &money_event_field, value), "event_id: not a UUID.");
    CHECK_EQ_STR(test, uuid_answer("{\"event_id\":\"x\"}", &money_event_field, value), "event_id: not a UUID.");
    CHECK_EQ_STR(test, uuid_answer("{}", &shifts_series_field, value), "series_id must be a UUID");
    CHECK_EQ_STR(test, uuid_answer("{\"series_id\":[]}", &shifts_series_field, value), "series_id must be a UUID");
}

static void t_uuid_absent_optional_keeps_the_value(ctest_t *test) {
    args_reader *reader = argtext_kit_open("{\"date\":\"2031-02-03\"}");
    uint8_t value[ARGTEXT_UUID_BYTES];
    memcpy(value, untouched, sizeof value);
    CHECK_EQ_U64(test, argtext_uuid(reader, &money_event_field, value), ARGS_ABSENT);
    CHECK(test, !args_failing(reader));
    CHECK_EQ_STR(test, kit_text(), "");
    CHECK_EQ_MEM(test, value, sizeof value, untouched, sizeof untouched);
}

CTEST_SUITE("argtext_uuid", {"uuid_reads_either_case_into_sixteen_bytes", t_uuid_reads_either_case_into_sixteen_bytes},
            {"uuid_refuses_any_other_shape_untrimmed", t_uuid_refuses_any_other_shape_untrimmed},
            {"uuid_texts_per_caller", t_uuid_texts_per_caller},
            {"uuid_absent_optional_keeps_the_value", t_uuid_absent_optional_keeps_the_value})
