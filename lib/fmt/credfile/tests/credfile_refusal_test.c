#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/fmt/credfile/tests/credkit.h"

static const char at_one[] = "the credentials file is invalid at line 1";

static credfile own_file;
static char own_memory[CREDKIT_WHY_BYTES];
static char short_memory[sizeof at_one];

static void t_no_refusal_names_a_value(ctest_t *test) {
    static const credkit_refusal rows[] = {
        {"A=fake-a\nB=fake-b\r\n", "the credentials file is invalid at line 2: the line holds a carriage return; lines end "
                                   "with LF alone", "fake"},
        {"fake-value\n", "the credentials file is invalid at line 1: the line is not KEY=VALUE with KEY of A-Z, 0-9 and _ "
                         "starting with a letter", "fake"},
        {"A=fake-a\nEMPTY=\n", "the credentials file is invalid at line 2: the value of EMPTY is empty", "fake"},
        {"A=fake-a\nA=fake-b\n", "the credentials file is invalid at line 2: the key A is given twice", "fake"},
        {"T=fake-t\nT_HOSTS=a.example,b.example,c.example,d.example,e.example\n",
         "the credentials file is invalid at line 2: T_HOSTS names more than 4 hosts", "example"},
        {"T=fake-t\nT_HOSTS=a.example,,b.example\n", "the credentials file is invalid at line 2: T_HOSTS names an empty host",
         "example"},
        {"T=fake-t\nT_HOSTS=Fake.Example\n", "the credentials file is invalid at line 2: T_HOSTS names a host that is not 1 to "
                                             "253 bytes of a-z, 0-9, . and - with no . or - at either end", "Fake"},
        {"T=fake-t\nT_HOSTS=b.example,b.example\n", "the credentials file is invalid at line 2: T_HOSTS names a host twice",
         "example"},
        {"T=fake-t\nU_HOSTS=fake.example\n",
         "the credentials file is invalid at line 2: U_HOSTS binds a name that is not a secret of the file", "fake"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_STR(test, credkit_refusal_fault(&rows[index]), NULL);
    }
}

static void t_no_refusal_of_a_long_value_or_a_nul_names_it(ctest_t *test) {
    static const char nul[] = "KEY=fake\0secret\n";
    char *room = credkit_room();
    memcpy(room, "LONG=fake", 9);
    memset(room + 9, 'w', CREDFILE_VALUE_MAX);
    CHECK_EQ_I64(test, credkit_load_bytes(room, 9u + CREDFILE_VALUE_MAX), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_hides("fake") && credkit_why_hides("ww") && credkit_why_printable());
    CHECK_EQ_I64(test, credkit_load_bytes(nul, sizeof nul - 1u), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_hides("fake") && credkit_why_hides("secret") && credkit_why_printable());
    room = credkit_room();
    memset(room, 0, CREDKIT_ROOM);
    CHECK_EQ_I64(test, credkit_load_bytes(room, CREDFILE_BYTES + 1u), CREDFILE_E_TOO_LARGE);
    CHECK(test, credkit_why_printable());
}

static void t_a_refusal_leaves_no_entry_behind(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("A=fake-a\nB=fake-b\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_file()->count, 2);
    CHECK_EQ_I64(test, credkit_load("A=fake-a\nB=fake-b\nC=\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_file()->bytes == NULL && credkit_file()->count == 0);
    CHECK(test, credkit_missing("A") && credkit_missing("B"));
    CHECK(test, credkit_file()->entry[0].key_len == 0 && credkit_file()->entry[1].value_len == 0);
}

static void t_the_text_is_appended_to_what_why_holds(ctest_t *test) {
    core_buf_t why;
    CHECK(test, core_buf_init(&why, own_memory, sizeof own_memory));
    core_buf_put_str(&why, core_str_from_cstr("lead: "));
    CHECK_EQ_I64(test, credfile_parse(&own_file, core_str_from_cstr("A=\n"), &why), CREDFILE_E_INVALID);
    CHECK_EQ_STR(test, core_buf_cstr(&why), "lead: the credentials file is invalid at line 1: the value of A is empty");
    CHECK_EQ_I64(test, credfile_parse(&own_file, core_str_from_cstr("A=1\n"), &why), CREDFILE_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&why), "lead: the credentials file is invalid at line 1: the value of A is empty");
}

static void t_a_short_why_keeps_the_pieces_that_fit(ctest_t *test) {
    core_buf_t why;
    CHECK(test, core_buf_init(&why, short_memory, sizeof short_memory));
    CHECK_EQ_I64(test, credfile_parse(&own_file, core_str_from_cstr("A=\n"), &why), CREDFILE_E_INVALID);
    CHECK_EQ_STR(test, core_buf_cstr(&why), at_one);
    CHECK(test, core_buf_overflow(&why));
    CHECK_EQ_U64(test, own_file.count, 0);
}

static void t_the_first_failing_rule_of_a_line_gives_the_text(ctest_t *test) {
    char *room = credkit_room();
    size_t len = 0;
    CHECK_EQ_I64(test, credkit_load("lower=\r\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 1: the line holds a carriage return; lines end "
                               "with LF alone"));
    CHECK_EQ_I64(test, credkit_load("# a comment=\n\n#\nB=\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 4: the value of B is empty"));
    len = credkit_put_keys(room, CREDFILE_KEYS, "=v\n");
    memcpy(room + len, "K0=v\nK48=v\n", 11);
    CHECK_EQ_I64(test, credkit_load_bytes(room, len + 11u), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 49: the key K0 is given twice"));
    memcpy(room + len, "K48=\n", 5);
    CHECK_EQ_I64(test, credkit_load_bytes(room, len + 5u), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 49: the value of K48 is empty"));
}

static void t_a_key_over_64_bytes_is_not_key_value(ctest_t *test) {
    char *room = credkit_room();
    memset(room, 'K', 65);
    memcpy(room + 65, "=fake", 5);
    CHECK_EQ_I64(test, credkit_load_bytes(room, 70), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 1: the line is not KEY=VALUE with KEY of A-Z, 0-9 "
                               "and _ starting with a letter"));
    CHECK(test, credkit_why_hides("KKK"));
}

static void t_line_numbers_count_every_lf(ctest_t *test) {
    char *room = credkit_room();
    memset(room, '\n', CREDFILE_BYTES - 1u);
    room[CREDFILE_BYTES - 1u] = 'x';
    CHECK_EQ_I64(test, credkit_load_bytes(room, CREDFILE_BYTES), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 16384: the line is not KEY=VALUE with KEY of A-Z, "
                               "0-9 and _ starting with a letter"));
    CHECK_EQ_I64(test, credkit_load_bytes(room, CREDFILE_BYTES - 1u), CREDFILE_OK);
    CHECK_EQ_I64(test, credkit_load(""), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_file()->count, 0);
}

CTEST_SUITE("credfile_refusal",
            {"no_refusal_names_a_value", t_no_refusal_names_a_value},
            {"no_refusal_of_a_long_value_or_a_nul_names_it", t_no_refusal_of_a_long_value_or_a_nul_names_it},
            {"a_refusal_leaves_no_entry_behind", t_a_refusal_leaves_no_entry_behind},
            {"the_text_is_appended_to_what_why_holds", t_the_text_is_appended_to_what_why_holds},
            {"a_short_why_keeps_the_pieces_that_fit", t_a_short_why_keeps_the_pieces_that_fit},
            {"the_first_failing_rule_of_a_line_gives_the_text", t_the_first_failing_rule_of_a_line_gives_the_text},
            {"a_key_over_64_bytes_is_not_key_value", t_a_key_over_64_bytes_is_not_key_value},
            {"line_numbers_count_every_lf", t_line_numbers_count_every_lf})
