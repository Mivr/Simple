#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/dump_new.h"

enum { LINES_MAX = 8 };

static char kept[LINES_MAX][DUMP_NEW_LINE_BYTES + 1];
static size_t kept_count;
static size_t refuse_after;
static dump_new_writer writer;

static bool keep(void *context, core_str_t line) {
    (void)context;
    if (kept_count >= refuse_after || kept_count == LINES_MAX) return false;
    memcpy(kept[kept_count], line.ptr, line.len);
    kept[kept_count][line.len] = '\0';
    kept_count++;
    return true;
}

static void start(size_t refuse) {
    kept_count = 0;
    refuse_after = refuse;
    dump_new_writer_init(&writer, NULL, (dump_new_sink){NULL, keep});
}

static void t_a_line_is_the_name_then_key_value_pairs(ctest_t *test) {
    start(LINES_MAX);
    dump_new_begin(&writer, "probe.line");
    dump_new_unsigned(&writer, "count", 42);
    dump_new_hex(&writer, "id", (const uint8_t *)"\x01\xab\xff", 3);
    dump_new_end(&writer);
    CHECK_EQ_I64(test, dump_new_status(&writer), DUMP_NEW_OK);
    CHECK_EQ_U64(test, kept_count, 1);
    CHECK_EQ_STR(test, kept[0], "probe.line count=42 id=01abff");
}

static void t_text_is_quoted_and_every_other_byte_is_hex_escaped(ctest_t *test) {
    start(LINES_MAX);
    dump_new_begin(&writer, "probe.text");
    dump_new_string(&writer, "value", (core_str_t){"a \"b\"\\\n\xd0\xb1~\x7f", 11});
    dump_new_end(&writer);
    CHECK_EQ_STR(test, kept[0], "probe.text value=\"a \\x22b\\x22\\x5c\\x0a\\xd0\\xb1~\\x7f\"");
}

static void t_a_text_field_stops_at_the_first_nul_and_a_string_keeps_it(ctest_t *test) {
    char field[8] = {'a', 'b', 0, 'c', 0, 0, 0, 0};
    start(LINES_MAX);
    dump_new_begin(&writer, "probe.nul");
    dump_new_text(&writer, "field", field, sizeof field);
    dump_new_string(&writer, "whole", (core_str_t){field, 4});
    dump_new_text(&writer, "full", "abcd", 4);
    dump_new_text(&writer, "none", field, 0);
    dump_new_end(&writer);
    CHECK_EQ_STR(test, kept[0], "probe.nul field=\"ab\" whole=\"ab\\x00c\" full=\"abcd\" none=\"\"");
}

static void t_signed_values_print_in_full_at_the_extremes(ctest_t *test) {
    start(LINES_MAX);
    dump_new_begin(&writer, "probe.sign");
    dump_new_signed(&writer, "low", INT64_MIN);
    dump_new_signed(&writer, "minus", -1);
    dump_new_signed(&writer, "zero", 0);
    dump_new_signed(&writer, "high", INT64_MAX);
    dump_new_unsigned(&writer, "top", UINT64_MAX);
    dump_new_end(&writer);
    CHECK_EQ_STR(test, kept[0],
                 "probe.sign low=-9223372036854775808 minus=-1 zero=0 high=9223372036854775807 top=18446744073709551615");
}

static void t_a_line_longer_than_the_buffer_is_refused_and_never_cut(ctest_t *test) {
    static char long_text[DUMP_NEW_LINE_BYTES];
    memset(long_text, 'x', sizeof long_text);
    start(LINES_MAX);
    dump_new_begin(&writer, "probe.long");
    dump_new_string(&writer, "value", (core_str_t){long_text, sizeof long_text});
    dump_new_end(&writer);
    CHECK_EQ_I64(test, dump_new_status(&writer), DUMP_NEW_LINE_TOO_LONG);
    CHECK_EQ_U64(test, kept_count, 0);
}

static void t_a_line_of_exactly_the_buffer_size_is_written(ctest_t *test) {
    static char fill[DUMP_NEW_LINE_BYTES];
    memset(fill, 'y', sizeof fill);
    start(LINES_MAX);
    dump_new_begin(&writer, "p");
    dump_new_string(&writer, "v", (core_str_t){fill, DUMP_NEW_LINE_BYTES - 6u});
    dump_new_end(&writer);
    CHECK_EQ_I64(test, dump_new_status(&writer), DUMP_NEW_OK);
    CHECK_EQ_U64(test, strlen(kept[0]), DUMP_NEW_LINE_BYTES);
}

static void t_a_refusing_sink_stops_the_dump(ctest_t *test) {
    start(1);
    dump_new_begin(&writer, "probe.first");
    dump_new_end(&writer);
    dump_new_begin(&writer, "probe.second");
    dump_new_end(&writer);
    dump_new_begin(&writer, "probe.third");
    dump_new_end(&writer);
    CHECK_EQ_I64(test, dump_new_status(&writer), DUMP_NEW_SINK);
    CHECK_EQ_U64(test, kept_count, 1);
    CHECK_EQ_U64(test, writer.lines, 1);
}

static void t_the_first_failure_is_kept(ctest_t *test) {
    start(LINES_MAX);
    dump_new_fail(&writer, DUMP_NEW_SELECTOR);
    dump_new_fail(&writer, DUMP_NEW_UNCLASSIFIED);
    dump_new_begin(&writer, "probe.after");
    dump_new_end(&writer);
    CHECK_EQ_I64(test, dump_new_status(&writer), DUMP_NEW_SELECTOR);
    CHECK_EQ_U64(test, kept_count, 0);
}

static void t_a_writer_without_a_sink_refuses_the_line(ctest_t *test) {
    dump_new_writer_init(&writer, NULL, (dump_new_sink){NULL, NULL});
    dump_new_begin(&writer, "probe.silent");
    dump_new_end(&writer);
    CHECK_EQ_I64(test, dump_new_status(&writer), DUMP_NEW_SINK);
}

CTEST_SUITE("dump_new_line", {"a_line_is_the_name_then_key_value_pairs", t_a_line_is_the_name_then_key_value_pairs},
            {"text_is_quoted_and_every_other_byte_is_hex_escaped", t_text_is_quoted_and_every_other_byte_is_hex_escaped},
            {"a_text_field_stops_at_the_first_nul_and_a_string_keeps_it",
             t_a_text_field_stops_at_the_first_nul_and_a_string_keeps_it},
            {"signed_values_print_in_full_at_the_extremes", t_signed_values_print_in_full_at_the_extremes},
            {"a_line_longer_than_the_buffer_is_refused_and_never_cut",
             t_a_line_longer_than_the_buffer_is_refused_and_never_cut},
            {"a_line_of_exactly_the_buffer_size_is_written", t_a_line_of_exactly_the_buffer_size_is_written},
            {"a_refusing_sink_stops_the_dump", t_a_refusing_sink_stops_the_dump},
            {"the_first_failure_is_kept", t_the_first_failure_is_kept},
            {"a_writer_without_a_sink_refuses_the_line", t_a_writer_without_a_sink_refuses_the_line})
