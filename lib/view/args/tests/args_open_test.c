#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

enum { ARENA_BYTES = 8192, TEXT_BYTES = 256, TINY_ARENA_BYTES = 64 };

static _Alignas(64) unsigned char arena_storage[ARENA_BYTES];
static char text_storage[TEXT_BYTES];

static bool open_text(args_reader *reader, core_arena_t *arena, core_buf_t *text, const char *json) {
    if (!core_arena_init(arena, arena_storage, sizeof arena_storage)) return false;
    if (!core_buf_init(text, text_storage, sizeof text_storage)) return false;
    return args_open(reader, arena, core_str_from_cstr(json), text);
}

static void t_open_reads_an_object_and_keeps_its_parts(ctest_t *test) {
    args_reader reader;
    core_arena_t arena;
    core_buf_t text;
    CHECK(test, open_text(&reader, &arena, &text, "{\"person\":2}"));
    CHECK(test, reader.arena == &arena);
    CHECK(test, reader.text == &text);
    CHECK(test, !reader.failed);
    CHECK(test, !args_failing(&reader));
    CHECK_EQ_U64(test, json_type(reader.root), JSON_OBJECT);
    CHECK_EQ_I64(test, reader.today, 0);
    CHECK(test, core_arena_used(&arena) > 0);
}

static void t_open_reads_the_empty_object(ctest_t *test) {
    args_reader reader;
    core_arena_t arena;
    core_buf_t text;
    CHECK(test, open_text(&reader, &arena, &text, "{}"));
    CHECK_EQ_U64(test, json_len(reader.root), 0);
}

static void t_open_refuses_a_tail_that_is_not_an_object(ctest_t *test) {
    static const char *const tails[] = {"", " ", "[]", "null", "1", "\"x\"", "true", "{", "{\"a\":}", "{} x"};
    for (size_t index = 0; index < sizeof tails / sizeof tails[0]; index++) {
        args_reader reader;
        core_arena_t arena;
        core_buf_t text;
        CHECK(test, !open_text(&reader, &arena, &text, tails[index]));
        CHECK(test, args_failing(&reader));
        CHECK_EQ_U64(test, core_buf_len(&text), 0);
    }
}

static void t_open_refuses_a_duplicate_key(ctest_t *test) {
    args_reader reader;
    core_arena_t arena;
    core_buf_t text;
    CHECK(test, !open_text(&reader, &arena, &text, "{\"person\":1,\"person\":2}"));
    CHECK(test, args_failing(&reader));
    CHECK(test, !open_text(&reader, &arena, &text, "{\"a\":{\"b\":1,\"b\":2}}"));
}

static void t_open_refuses_invalid_utf8_in_a_key(ctest_t *test) {
    args_reader reader;
    core_arena_t arena;
    core_buf_t text;
    CHECK(test, !open_text(&reader, &arena, &text, "{\"a\xff\":1}"));
    CHECK(test, !open_text(&reader, &arena, &text, "{\"a\xc3\":1}"));
}

static void t_open_refuses_missing_parts(ctest_t *test) {
    args_reader reader;
    core_arena_t arena;
    core_buf_t text;
    CHECK(test, core_arena_init(&arena, arena_storage, sizeof arena_storage));
    CHECK(test, core_buf_init(&text, text_storage, sizeof text_storage));
    CHECK(test, !args_open(NULL, &arena, core_str_from_cstr("{}"), &text));
    CHECK(test, !args_open(&reader, NULL, core_str_from_cstr("{}"), &text));
    CHECK(test, args_failing(&reader));
    CHECK(test, !args_open(&reader, &arena, core_str_from_cstr("{}"), NULL));
    CHECK(test, !args_open(&reader, &arena, (core_str_t){NULL, 2}, &text));
}

static void t_open_refuses_when_the_arena_is_too_small(ctest_t *test) {
    args_reader reader;
    core_arena_t arena;
    core_buf_t text;
    CHECK(test, core_arena_init(&arena, arena_storage, TINY_ARENA_BYTES));
    CHECK(test, core_buf_init(&text, text_storage, sizeof text_storage));
    CHECK(test, !args_open(&reader, &arena, core_str_from_cstr("{\"a\":[1,2,3,4,5,6,7,8,9,10,11,12]}"), &text));
    CHECK(test, args_failing(&reader));
    CHECK_EQ_U64(test, core_arena_used(&arena), 0);
}

static void t_a_reader_that_did_not_open_reads_nothing(ctest_t *test) {
    args_reader reader;
    core_arena_t arena;
    core_buf_t text;
    static const args_field person = {.name = "person", .missing = "person is required"};
    uint64_t value = 7;
    CHECK(test, !open_text(&reader, &arena, &text, "[1]"));
    CHECK_EQ_U64(test, args_u64(&reader, &person, &value), ARGS_FAILED);
    CHECK(test, !args_known(&reader, NULL));
    args_fail(&reader, "late");
    CHECK_EQ_U64(test, value, 7);
    CHECK_EQ_U64(test, core_buf_len(&text), 0);
}

static void t_a_zeroed_reader_is_failing_after_its_first_read(ctest_t *test) {
    args_reader reader;
    static const args_field person = {.name = "person"};
    const json_value_t *value = NULL;
    memset(&reader, 0, sizeof reader);
    CHECK_EQ_U64(test, args_presence(&reader, &person, &value), ARGS_FAILED);
    CHECK(test, args_failing(&reader));
    CHECK(test, args_failing(NULL));
    CHECK(test, args_value(NULL, "person") == NULL);
}

static void t_value_finds_a_member_by_exact_name(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"Person\":1,\"person\":2,\"a\\u0000b\":3}");
    int64_t read = 0;
    CHECK(test, json_get_i64(args_value(reader, "person"), &read));
    CHECK_EQ_I64(test, read, 2);
    CHECK(test, args_value(reader, "PERSON") == NULL);
    CHECK(test, args_value(reader, "a") == NULL);
    CHECK(test, args_value(reader, NULL) == NULL);
    args_fail(reader, "x");
    CHECK(test, args_value(reader, "Person") != NULL);
}

CTEST_SUITE("args_open",
            {"open_reads_an_object_and_keeps_its_parts", t_open_reads_an_object_and_keeps_its_parts},
            {"open_reads_the_empty_object", t_open_reads_the_empty_object},
            {"open_refuses_a_tail_that_is_not_an_object", t_open_refuses_a_tail_that_is_not_an_object},
            {"open_refuses_a_duplicate_key", t_open_refuses_a_duplicate_key},
            {"open_refuses_invalid_utf8_in_a_key", t_open_refuses_invalid_utf8_in_a_key},
            {"open_refuses_missing_parts", t_open_refuses_missing_parts},
            {"open_refuses_when_the_arena_is_too_small", t_open_refuses_when_the_arena_is_too_small},
            {"a_reader_that_did_not_open_reads_nothing", t_a_reader_that_did_not_open_reads_nothing},
            {"a_zeroed_reader_is_failing_after_its_first_read", t_a_zeroed_reader_is_failing_after_its_first_read},
            {"value_finds_a_member_by_exact_name", t_value_finds_a_member_by_exact_name})
