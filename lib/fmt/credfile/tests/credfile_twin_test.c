#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/fmt/credfile/tests/credkit.h"

static const char not_key_value[] =
    "the credentials file is invalid at line 2: the line is not KEY=VALUE with KEY of A-Z, 0-9 and _ starting with a letter";

static void t_keys_comments_empty_lines_and_a_last_line_without_lf(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("# invented values\n\nEXAMPLE_HOST=pos.example.com\nEXAMPLE_TOKEN=fake= key ==\nB2=x"),
                 CREDFILE_OK);
    CHECK(test, credkit_value_is("EXAMPLE_HOST", "pos.example.com"));
    CHECK(test, credkit_value_is("EXAMPLE_TOKEN", "fake= key =="));
    CHECK(test, credkit_value_is("B2", "x"));
    CHECK(test, credkit_missing("EXAMPLE_MISSING"));
    CHECK(test, credkit_missing("example_host"));
    CHECK_EQ_U64(test, core_buf_len(credkit_why()), 0);
}

static void t_without_a_file_every_key_is_missing(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("EXAMPLE_HOST=pos.example.com\n"), CREDFILE_OK);
    credfile_forget(credkit_file_to_change());
    CHECK(test, credkit_missing("EXAMPLE_HOST"));
    CHECK(test, credkit_file()->bytes == NULL && credkit_file()->count == 0);
    credfile_forget(NULL);
}

static credfile own_file;
static char own_memory[64];

static void t_a_missing_file_cannot_be_read(ctest_t *test) {
    core_buf_t why;
    CHECK(test, core_buf_init(&why, own_memory, sizeof own_memory));
    credfile_put_unreadable(&why);
    CHECK_EQ_STR(test, core_buf_cstr(&why), "cannot read the credentials file");
    CHECK_EQ_I64(test, credfile_parse(NULL, core_str_from_cstr("A=1"), &why), CREDFILE_E_ARG);
    CHECK_EQ_I64(test, credfile_parse(&own_file, core_str_from_cstr("A=1"), NULL), CREDFILE_E_ARG);
    CHECK_EQ_I64(test, credfile_parse(&own_file, (core_str_t){NULL, 1}, &why), CREDFILE_E_ARG);
    CHECK_EQ_STR(test, core_buf_cstr(&why), "cannot read the credentials file");
    CHECK_EQ_I64(test, credfile_parse(&own_file, (core_str_t){NULL, 0}, &why), CREDFILE_OK);
    CHECK_EQ_U64(test, own_file.count, 0);
}

static void t_a_file_larger_than_the_limit_is_refused(ctest_t *test) {
    core_buf_t why;
    memset(credkit_room(), '#', CREDKIT_ROOM);
    CHECK_EQ_I64(test, credkit_load_bytes(credkit_room(), CREDFILE_BYTES), CREDFILE_OK);
    CHECK_EQ_I64(test, credkit_load_bytes(credkit_room(), CREDFILE_BYTES + 1u), CREDFILE_E_TOO_LARGE);
    CHECK(test, credkit_why_is("the credentials file is larger than 16384 bytes"));
    CHECK(test, core_buf_init(&why, own_memory, sizeof own_memory));
    credfile_put_too_large(&why);
    CHECK_EQ_STR(test, core_buf_cstr(&why), "the credentials file is larger than 16384 bytes");
}

static void t_a_malformed_line_names_its_number_and_no_bytes_of_it(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("A=1\nfake-secret-without-key\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is(not_key_value));
    CHECK(test, credkit_why_hides("fake-secret"));
    CHECK(test, credkit_missing("A"));
    CHECK_EQ_I64(test, credkit_load("lower=fake-secret\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_hides("lower") && credkit_why_hides("fake-secret"));
    CHECK_EQ_I64(test, credkit_load("1KEY=v\n"), CREDFILE_E_INVALID);
    CHECK_EQ_I64(test, credkit_load("=v\n"), CREDFILE_E_INVALID);
    CHECK_EQ_I64(test, credkit_load("KEY-1=v\n"), CREDFILE_E_INVALID);
    CHECK_EQ_I64(test, credkit_load(" KEY=v\n"), CREDFILE_E_INVALID);
}

static void t_a_carriage_return_anywhere_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("A=1\r\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 1: the line holds a carriage return; lines end "
                               "with LF alone"));
    CHECK_EQ_I64(test, credkit_load("A=1\n# note\r\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 2: the line holds a carriage return; lines end "
                               "with LF alone"));
}

static void t_a_repeated_key_names_the_key_but_not_the_value(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("EXAMPLE_TOKEN=fake-first\nEXAMPLE_TOKEN=fake-second\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 2: the key EXAMPLE_TOKEN is given twice"));
    CHECK(test, credkit_why_hides("fake-first") && credkit_why_hides("fake-second"));
    CHECK(test, credkit_missing("EXAMPLE_TOKEN"));
}

static void t_a_value_over_the_limit_names_the_key_but_not_the_value(ctest_t *test) {
    char *room = credkit_room();
    size_t len = 5u + CREDFILE_VALUE_MAX;
    memcpy(room, "LONG=", 5);
    memset(room + 5, 'v', CREDFILE_VALUE_MAX + 1u);
    CHECK_EQ_I64(test, credkit_load_bytes(room, len), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_value("LONG").len, CREDFILE_VALUE_MAX);
    CHECK_EQ_I64(test, credkit_load_bytes(room, len + 1u), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 1: the value of LONG is longer than 4096 bytes"));
    CHECK(test, credkit_why_hides("vv"));
}

static void t_an_empty_value_or_a_nul_names_the_key(ctest_t *test) {
    static const char nul[] = "KEY=fake\0secret\n";
    CHECK_EQ_I64(test, credkit_load("A=1\nEMPTY=\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 2: the value of EMPTY is empty"));
    CHECK_EQ_I64(test, credkit_load_bytes(nul, sizeof nul - 1u), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 1: the value of KEY holds a NUL byte"));
    CHECK(test, credkit_why_hides("fake"));
}

static void t_keys_of_64_bytes_and_48_keys_are_the_limits(ctest_t *test) {
    char *room = credkit_room();
    size_t len = credkit_put_keys(room, CREDFILE_KEYS, "=v\n");
    CHECK_EQ_I64(test, credkit_load_bytes(room, len), CREDFILE_OK);
    CHECK(test, credkit_value_is("K47", "v"));
    len = credkit_put_keys(room, CREDFILE_KEYS + 1u, "=v\n");
    CHECK_EQ_I64(test, credkit_load_bytes(room, len), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 49: it has more than 48 keys"));
    memset(room, 'K', 64);
    memcpy(room + 64, "=v", 2);
    CHECK_EQ_I64(test, credkit_load_bytes(room, 66), CREDFILE_OK);
    memset(room, 'K', 65);
    memcpy(room + 65, "=v", 2);
    CHECK_EQ_I64(test, credkit_load_bytes(room, 67), CREDFILE_E_INVALID);
}

CTEST_SUITE("credfile_twin",
            {"keys_comments_empty_lines_and_a_last_line_without_lf", t_keys_comments_empty_lines_and_a_last_line_without_lf},
            {"without_a_file_every_key_is_missing", t_without_a_file_every_key_is_missing},
            {"a_missing_file_cannot_be_read", t_a_missing_file_cannot_be_read},
            {"a_file_larger_than_the_limit_is_refused", t_a_file_larger_than_the_limit_is_refused},
            {"a_malformed_line_names_its_number_and_no_bytes_of_it", t_a_malformed_line_names_its_number_and_no_bytes_of_it},
            {"a_carriage_return_anywhere_is_refused", t_a_carriage_return_anywhere_is_refused},
            {"a_repeated_key_names_the_key_but_not_the_value", t_a_repeated_key_names_the_key_but_not_the_value},
            {"a_value_over_the_limit_names_the_key_but_not_the_value", t_a_value_over_the_limit_names_the_key_but_not_the_value},
            {"an_empty_value_or_a_nul_names_the_key", t_an_empty_value_or_a_nul_names_the_key},
            {"keys_of_64_bytes_and_48_keys_are_the_limits", t_keys_of_64_bytes_and_48_keys_are_the_limits})
