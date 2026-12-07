#include "ctest/ctest.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/argtext/tests/kit.h"

static const char title_control[] = "title must be one line without control characters";
static const char body_control[] = "body may contain line breaks and tabs but no other control characters";
static const char text_control[] = "text may contain line breaks and tabs but no other control characters";

static const args_field title_field = {.name = "title", .missing = "title is required",
                                       .wrong = "title must be a string", .bad = title_control, .low = 1,
                                       .high = 160};
static const args_field note_field = {.name = "note", .wrong = "note must be a string",
                                      .bad = "note must be one line without control characters", .high = 48};
static const args_field body_field = {.name = "body", .wrong = "body must be a string", .bad = body_control,
                                      .high = 4096};
static const args_field comment_field = {.name = "text", .missing = "text is required",
                                         .wrong = "text must be a string", .bad = text_control, .low = 1,
                                         .high = 1024};

static void t_feedback_line_trims_and_drops_carriage_returns(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"title\":\"  Door \\r\\n\"}", ARGS_GIVEN, "", "Door", 0},
        {"{\"title\":\"Do\\ror\"}", ARGS_GIVEN, "", "Door", 0},
        {"{\"title\":\"\\u000b\\u000cA b\\t \"}", ARGS_GIVEN, "", "A b", 0},
        {"{\"title\":\"A\\tb\"}", ARGS_FAILED, title_control, NULL, 0},
        {"{\"title\":\"A\\nb\"}", ARGS_FAILED, title_control, NULL, 0},
        {"{\"title\":\"A\\u007fb\"}", ARGS_FAILED, title_control, NULL, 0},
        {"{\"title\":\"A\\u0000\"}", ARGS_FAILED, title_control, NULL, 0},
        {"{\"title\":5}", ARGS_FAILED, "title must be a string", NULL, 0},
        {"{}", ARGS_FAILED, "title is required", NULL, 0},
    };
    static const kit_table table = {argtext_feedback_line, &title_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_feedback_lines_keep_tabs_and_line_breaks(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"body\":\"\\r\\n Step 1\\r\\n\\tStep 2 \\n\"}", ARGS_GIVEN, "", "Step 1\n\tStep 2", 0},
        {"{\"body\":\"a\\u000bb\"}", ARGS_FAILED, body_control, NULL, 0},
        {"{\"body\":\"a\\u0000b\"}", ARGS_FAILED, body_control, NULL, 0},
        {"{\"body\":\" \\r\\n \"}", ARGS_GIVEN, "", "", 0},
        {"{\"body\":\"\"}", ARGS_GIVEN, "", "", 0},
        {"{}", ARGS_ABSENT, "", NULL, 0},
        {"{\"body\":[]}", ARGS_FAILED, "body must be a string", NULL, 0},
    };
    static const kit_table table = {argtext_feedback_lines, &body_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_feedback_empty_is_refused_only_when_low_is_one(ctest_t *test) {
    static const kit_row comment_rows[] = {
        {"{\"text\":\" \\r \"}", ARGS_FAILED, "text must not be empty", NULL, 0},
        {"{\"text\":\"\"}", ARGS_FAILED, "text must not be empty", NULL, 0},
        {"{\"text\":\"\\u0001\"}", ARGS_FAILED, text_control, NULL, 0},
    };
    static const kit_row note_rows[] = {
        {"{\"note\":\"  \"}", ARGS_GIVEN, "", "", 0},
        {"{\"note\":\"a\\tb\"}", ARGS_FAILED, "note must be one line without control characters", NULL, 0},
    };
    static const kit_table comment_table = {argtext_feedback_lines, &comment_field, comment_rows, 3};
    static const kit_table note_table = {argtext_feedback_line, &note_field, note_rows, 2};
    CHECK_EQ_STR(test, argtext_kit_rows(&comment_table), "");
    CHECK_EQ_STR(test, argtext_kit_rows(&note_table), "");
}

static void t_feedback_too_long_counts_bytes_without_carriage_returns(ctest_t *test) {
    core_str_t value = {NULL, 0};
    CHECK_EQ_U64(test, argtext_feedback_line(argtext_kit_open(kit_filled("note", 'n', 48)), &note_field, &value), ARGS_GIVEN);
    CHECK_EQ_U64(test, value.len, 48);
    CHECK_EQ_U64(test, argtext_feedback_line(argtext_kit_open(kit_filled("note", 'n', 50)), &note_field, &value),
                 ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(),
                 "note is too long: 50 bytes, the limit is 48 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 2 bytes");
    CHECK_EQ_U64(test, argtext_feedback_lines(argtext_kit_open(kit_filled("body", 'b', 4097)), &body_field, &value),
                 ARGS_FAILED);
    CHECK_EQ_STR(test, kit_text(),
                 "body is too long: 4097 bytes, the limit is 4096 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes");
    CHECK_EQ_U64(test, argtext_feedback_line(argtext_kit_open("{\"note\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\r\\ra"
                                                      "a\"}"),
                                             &note_field, &value),
                 ARGS_GIVEN);
    CHECK_EQ_U64(test, value.len, 48);
}

static void t_feedback_checks_control_then_empty_then_length(ctest_t *test) {
    static const args_field short_title = {.name = "title", .wrong = "title must be a string", .bad = title_control,
                                           .low = 1, .high = 2};
    static const kit_row rows[] = {
        {"{\"title\":\"abc\\u0001\"}", ARGS_FAILED, title_control, NULL, 0},
        {"{\"title\":\"abc\"}", ARGS_FAILED,
         "title is too long: 3 bytes, the limit is 2 bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a "
         "Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes",
         NULL, 0},
        {"{\"title\":\"\\t\"}", ARGS_FAILED, "title must not be empty", NULL, 0},
    };
    static const kit_table table = {argtext_feedback_line, &short_title, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_feedback_without_arena_room_fails_with_no_text(ctest_t *test) {
    static _Alignas(16) unsigned char tiny[16];
    core_arena_t full;
    core_str_t value = {NULL, 0};
    args_reader *reader = argtext_kit_open("{\"title\":\"a\\rb\"}");
    CHECK(test, core_arena_init(&full, tiny, sizeof tiny) && core_arena_alloc(&full, sizeof tiny, 1) != NULL);
    reader->arena = &full;
    CHECK_EQ_U64(test, argtext_feedback_line(reader, &title_field, &value), ARGS_FAILED);
    CHECK(test, args_failing(reader));
    CHECK_EQ_STR(test, kit_text(), "");
    reader = argtext_kit_open("{\"title\":\"ab\"}");
    reader->arena = &full;
    CHECK_EQ_U64(test, argtext_feedback_line(reader, &title_field, &value), ARGS_GIVEN);
    CHECK_EQ_MEM(test, value.ptr, value.len, "ab", 2);
}

CTEST_SUITE("argtext_feedback",
            {"feedback_line_trims_and_drops_carriage_returns", t_feedback_line_trims_and_drops_carriage_returns},
            {"feedback_lines_keep_tabs_and_line_breaks", t_feedback_lines_keep_tabs_and_line_breaks},
            {"feedback_empty_is_refused_only_when_low_is_one", t_feedback_empty_is_refused_only_when_low_is_one},
            {"feedback_too_long_counts_bytes_without_carriage_returns",
             t_feedback_too_long_counts_bytes_without_carriage_returns},
            {"feedback_checks_control_then_empty_then_length", t_feedback_checks_control_then_empty_then_length},
            {"feedback_without_arena_room_fails_with_no_text", t_feedback_without_arena_room_fails_with_no_text})
