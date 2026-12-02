#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/fmt/credfile/tests/credkit.h"

static void t_a_value_is_a_view_into_the_given_bytes(ctest_t *test) {
    const char *room = credkit_room();
    CHECK_EQ_I64(test, credkit_load("AB=fake\nC=x\n"), CREDFILE_OK);
    CHECK(test, credkit_value("AB").ptr == room + 3 && credkit_value("AB").len == 4);
    CHECK(test, credkit_value("C").ptr == room + 10 && credkit_value("C").len == 1);
    CHECK(test, credkit_file()->bytes == room);
    CHECK_EQ_U64(test, credkit_file()->entry[0].line, 1);
    CHECK_EQ_U64(test, credkit_file()->entry[1].line, 2);
}

static void t_a_value_keeps_every_byte_but_nul_cr_and_lf(ctest_t *test) {
    static const char odd[] = "A= spaced \t\nB=#not a comment\nC=\x01\x7f\xff\xc3\xa9\n";
    CHECK_EQ_I64(test, credkit_load_bytes(odd, sizeof odd - 1u), CREDFILE_OK);
    CHECK(test, credkit_value_is("A", " spaced \t"));
    CHECK(test, credkit_value_is("B", "#not a comment"));
    CHECK(test, credkit_value_is("C", "\x01\x7f\xff\xc3\xa9"));
}

static void t_a_name_is_matched_byte_for_byte(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("KEY_1=fake\n"), CREDFILE_OK);
    CHECK(test, credkit_value_is("KEY_1", "fake"));
    CHECK(test, credkit_missing("key_1") && credkit_missing("KEY_") && credkit_missing("KEY_12"));
    CHECK(test, credkit_missing(""));
    CHECK(test, credfile_value(credkit_file(), (core_str_t){NULL, 5}).ptr == NULL);
    CHECK(test, credfile_value(NULL, core_str_from_cstr("KEY_1")).ptr == NULL);
}

static void t_an_index_with_a_count_over_the_limit_finds_nothing(ctest_t *test) {
    credfile *file = credkit_file_to_change();
    CHECK_EQ_I64(test, credkit_load("S=fake\nS_HOSTS=a.example\n"), CREDFILE_OK);
    file->count = CREDFILE_KEYS + 1u;
    CHECK(test, credkit_missing("S"));
    CHECK_EQ_U64(test, credkit_hosts("S").count, 0);
}

static void t_a_comment_or_empty_file_holds_no_key(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("# only=a comment\n#\n\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_file()->count, 0);
    CHECK(test, credkit_missing("# only"));
    CHECK_EQ_I64(test, credkit_load("\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_file()->count, 0);
}

CTEST_SUITE("credfile_lookup",
            {"a_value_is_a_view_into_the_given_bytes", t_a_value_is_a_view_into_the_given_bytes},
            {"a_value_keeps_every_byte_but_nul_cr_and_lf", t_a_value_keeps_every_byte_but_nul_cr_and_lf},
            {"a_name_is_matched_byte_for_byte", t_a_name_is_matched_byte_for_byte},
            {"an_index_with_a_count_over_the_limit_finds_nothing", t_an_index_with_a_count_over_the_limit_finds_nothing},
            {"a_comment_or_empty_file_holds_no_key", t_a_comment_or_empty_file_holds_no_key})
