#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

static void t_a_line_is_the_name_then_key_value_pairs(ctest_t *test) {
    dump_old_writer *writer;
    dump_old_fx_reset();
    writer = fx_writer();
    dump_old_begin(writer, "probe.line");
    dump_old_unsigned(writer, "count", 42);
    dump_old_hex(writer, "id", (const uint8_t *)"\x01\xab\xff", 3);
    dump_old_end(writer);
    CHECK_EQ_I64(test, dump_old_status(writer), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), "probe.line count=42 id=01abff");
}

static void t_text_is_quoted_and_every_other_byte_is_hex_escaped(ctest_t *test) {
    dump_old_writer *writer;
    dump_old_fx_reset();
    writer = fx_writer();
    dump_old_begin(writer, "probe.text");
    dump_old_string(writer, "value", (core_str_t){"a \"b\"\\\n\xd0\xb1~\x7f", 11});
    dump_old_end(writer);
    CHECK_EQ_STR(test, fx_line(0), "probe.text value=\"a \\x22b\\x22\\x5c\\x0a\\xd0\\xb1~\\x7f\"");
}

static void t_a_text_field_stops_at_the_first_nul_and_a_string_keeps_it(ctest_t *test) {
    dump_old_writer *writer;
    char field[8] = {'a', 'b', 0, 'c', 0, 0, 0, 0};
    dump_old_fx_reset();
    writer = fx_writer();
    dump_old_begin(writer, "probe.nul");
    dump_old_text(writer, "field", field, sizeof field);
    dump_old_string(writer, "whole", (core_str_t){field, 4});
    dump_old_text(writer, "full", "abcd", 4);
    dump_old_text(writer, "none", field, 0);
    dump_old_end(writer);
    CHECK_EQ_STR(test, fx_line(0), "probe.nul field=\"ab\" whole=\"ab\\x00c\" full=\"abcd\" none=\"\"");
}

static void t_signed_values_print_in_full_at_the_extremes(ctest_t *test) {
    dump_old_writer *writer;
    dump_old_fx_reset();
    writer = fx_writer();
    dump_old_begin(writer, "probe.sign");
    dump_old_signed(writer, "low", INT64_MIN);
    dump_old_signed(writer, "minus", -1);
    dump_old_signed(writer, "zero", 0);
    dump_old_signed(writer, "high", INT64_MAX);
    dump_old_unsigned(writer, "top", UINT64_MAX);
    dump_old_end(writer);
    CHECK_EQ_STR(test, fx_line(0),
                 "probe.sign low=-9223372036854775808 minus=-1 zero=0 high=9223372036854775807 top=18446744073709551615");
}

static void t_a_line_longer_than_the_buffer_is_refused_and_never_cut(ctest_t *test) {
    dump_old_writer *writer;
    static char long_text[DUMP_OLD_LINE_BYTES];
    memset(long_text, 'x', sizeof long_text);
    dump_old_fx_reset();
    writer = fx_writer();
    dump_old_begin(writer, "probe.long");
    dump_old_string(writer, "value", (core_str_t){long_text, sizeof long_text});
    dump_old_end(writer);
    CHECK_EQ_I64(test, dump_old_status(writer), DUMP_OLD_LINE_TOO_LONG);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

static void t_a_line_of_exactly_the_buffer_size_is_written(ctest_t *test) {
    dump_old_writer *writer;
    static char fill[DUMP_OLD_LINE_BYTES];
    memset(fill, 'y', sizeof fill);
    dump_old_fx_reset();
    writer = fx_writer();
    dump_old_begin(writer, "p");
    dump_old_string(writer, "v", (core_str_t){fill, DUMP_OLD_LINE_BYTES - 6u});
    dump_old_end(writer);
    CHECK_EQ_I64(test, dump_old_status(writer), DUMP_OLD_OK);
    CHECK_EQ_U64(test, strlen(fx_line(0)), DUMP_OLD_LINE_BYTES);
}

static void t_a_refusing_sink_stops_the_dump(ctest_t *test) {
    dump_old_writer *writer;
    dump_old_fx_reset();
    fx_refuse_after(1);
    writer = fx_writer();
    dump_old_begin(writer, "probe.first");
    dump_old_end(writer);
    dump_old_begin(writer, "probe.second");
    dump_old_end(writer);
    dump_old_begin(writer, "probe.third");
    dump_old_end(writer);
    CHECK_EQ_I64(test, dump_old_status(writer), DUMP_OLD_SINK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_U64(test, writer->lines, 1);
}

static void t_the_first_failure_is_kept(ctest_t *test) {
    dump_old_writer *writer;
    dump_old_fx_reset();
    writer = fx_writer();
    dump_old_fail(writer, DUMP_OLD_SYNC);
    dump_old_fail(writer, DUMP_OLD_SLICE);
    dump_old_begin(writer, "probe.after");
    dump_old_end(writer);
    CHECK_EQ_I64(test, dump_old_status(writer), DUMP_OLD_SYNC);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

static void t_a_missing_slice_is_refused(ctest_t *test) {
    dump_old_writer *writer;
    dump_old_fx_reset();
    fx_forget_slice(CLUB_SLICE_PEOPLE);
    writer = fx_writer();
    CHECK(test, dump_old_slice(writer, CLUB_SLICE_PEOPLE, 0) == NULL);
    CHECK_EQ_I64(test, dump_old_status(writer), DUMP_OLD_SLICE);
}

static void t_a_slice_of_another_size_is_refused(ctest_t *test) {
    dump_old_writer *writer;
    dump_old_fx_reset();
    writer = fx_writer();
    CHECK(test, dump_old_slice(writer, CLUB_SLICE_PEOPLE, 16) == NULL);
    CHECK_EQ_I64(test, dump_old_status(writer), DUMP_OLD_SLICE);
}

static void t_no_slices_at_all_is_refused(ctest_t *test) {
    static dump_old_writer writer;
    size_t bytes = 7;
    dump_old_writer_init(&writer, NULL, fx_sink());
    CHECK(test, dump_old_slice_any(&writer, CLUB_SLICE_CALENDAR, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_I64(test, dump_old_status(&writer), DUMP_OLD_SLICE);
}

CTEST_SUITE("dump_old_line", {"a_line_is_the_name_then_key_value_pairs", t_a_line_is_the_name_then_key_value_pairs},
            {"text_is_quoted_and_every_other_byte_is_hex_escaped", t_text_is_quoted_and_every_other_byte_is_hex_escaped},
            {"a_text_field_stops_at_the_first_nul_and_a_string_keeps_it",
             t_a_text_field_stops_at_the_first_nul_and_a_string_keeps_it},
            {"signed_values_print_in_full_at_the_extremes", t_signed_values_print_in_full_at_the_extremes},
            {"a_line_longer_than_the_buffer_is_refused_and_never_cut",
             t_a_line_longer_than_the_buffer_is_refused_and_never_cut},
            {"a_line_of_exactly_the_buffer_size_is_written", t_a_line_of_exactly_the_buffer_size_is_written},
            {"a_refusing_sink_stops_the_dump", t_a_refusing_sink_stops_the_dump},
            {"the_first_failure_is_kept", t_the_first_failure_is_kept},
            {"a_missing_slice_is_refused", t_a_missing_slice_is_refused},
            {"a_slice_of_another_size_is_refused", t_a_slice_of_another_size_is_refused},
            {"no_slices_at_all_is_refused", t_no_slices_at_all_is_refused})
