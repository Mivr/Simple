#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/fmt/credfile/tests/credkit.h"

static const char bad_host[] = " names a host that is not 1 to 253 bytes of a-z, 0-9, . and - with no . or - at either end";

static char want[CREDKIT_WHY_BYTES];

static uint32_t hosts_count(const char *name) { return credkit_hosts(name).count; }

static bool refused_as(ctest_t *test, const char *text, const char *line_and_key, const char *tail) {
    core_buf_t built;
    CHECK(test, core_buf_init(&built, want, sizeof want));
    core_buf_put_str(&built, core_str_from_cstr("the credentials file is invalid at line "));
    core_buf_put_str(&built, core_str_from_cstr(line_and_key));
    core_buf_put_str(&built, core_str_from_cstr(tail));
    return credkit_load(text) == CREDFILE_E_INVALID && credkit_why_is(want) && credkit_file()->count == 0;
}

static void t_a_secret_is_bound_to_the_hosts_of_its_hosts_line(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("D1_TOKEN=fake-token\nD1_TOKEN_HOSTS=api.example.com,b-2.example.net\n"), CREDFILE_OK);
    CHECK(test, credkit_value_is("D1_TOKEN", "fake-token"));
    CHECK(test, credkit_hosts_are("D1_TOKEN", "api.example.com,b-2.example.net"));
    CHECK_EQ_U64(test, hosts_count("D1_TOKEN"), 2);
    CHECK_EQ_U64(test, core_buf_len(credkit_why()), 0);
}

static void t_the_hosts_line_may_come_before_its_secret(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("EXAMPLE_KEY_HOSTS=pay.example.org\n# invented\nEXAMPLE_KEY=fake\n"), CREDFILE_OK);
    CHECK(test, credkit_hosts_are("EXAMPLE_KEY", "pay.example.org"));
}

static void t_a_hosts_line_is_never_a_secret(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("A=fake\nA_HOSTS=a.example\n"), CREDFILE_OK);
    CHECK(test, credkit_missing("A_HOSTS"));
    CHECK_EQ_U64(test, hosts_count("A_HOSTS"), 0);
    CHECK(test, credkit_hosts_are("A", "a.example"));
}

static void t_a_secret_without_a_hosts_line_is_bound_to_no_host(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("ACCESS_AUDIENCE=fake-audience\nB=fake\nB_HOSTS=b.example\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, hosts_count("ACCESS_AUDIENCE"), 0);
    CHECK_EQ_U64(test, hosts_count("MISSING"), 0);
    CHECK_EQ_U64(test, hosts_count("b"), 0);
    CHECK_EQ_U64(test, hosts_count(""), 0);
    CHECK_EQ_U64(test, credfile_hosts_of(NULL, core_str_from_cstr("B")).count, 0);
    CHECK_EQ_U64(test, credfile_hosts_of(credkit_file(), (core_str_t){NULL, 1}).count, 0);
}

static void t_four_hosts_are_the_limit_and_a_fifth_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("T=fake\nT_HOSTS=a.example,b.example,c.example,d.example\n"), CREDFILE_OK);
    CHECK(test, credkit_hosts_are("T", "a.example,b.example,c.example,d.example"));
    CHECK(test, refused_as(test, "T=fake\nT_HOSTS=a.example,b.example,c.example,d.example,e.example\n", "2: T_HOSTS",
                           " names more than 4 hosts"));
    CHECK(test, refused_as(test, "T=fake\nT_HOSTS=a.example,b.example,c.example,d.example,\n", "2: T_HOSTS",
                           " names more than 4 hosts"));
}

static void t_an_empty_host_is_refused(ctest_t *test) {
    CHECK(test, refused_as(test, "T=fake\nT_HOSTS=,a.example\n", "2: T_HOSTS", " names an empty host"));
    CHECK(test, refused_as(test, "T=fake\nT_HOSTS=a.example,\n", "2: T_HOSTS", " names an empty host"));
    CHECK(test, refused_as(test, "T=fake\nT_HOSTS=a.example,,b.example\n", "2: T_HOSTS", " names an empty host"));
    CHECK(test, refused_as(test, "T=fake\nT_HOSTS=,\n", "2: T_HOSTS", " names an empty host"));
    CHECK(test, refused_as(test, "T=fake\nT_HOSTS=\n", "2: the value of T_HOSTS", " is empty"));
}

static void t_a_host_follows_the_issuer_host_rule(ctest_t *test) {
    static const char *const refused[] = {"API.example.com", "a.example.com:443", "https://a.example", "-a.example",
                                          "a.example-",      ".a.example",         "a.example.",        "a example",
                                          "a_b.example",     "a.example/",        "a\tb",              "\xc3\xa9.example"};
    char *room = credkit_room();
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        char text[96] = "T=fake\nT_HOSTS=";
        strcat(text, refused[index]);
        CHECK(test, refused_as(test, text, "2: T_HOSTS", bad_host));
    }
    CHECK_EQ_I64(test, credkit_load("T=fake\nT_HOSTS=a..b,0,a-b.c-d,9.9.9.9\n"), CREDFILE_OK);
    memcpy(room, "T=fake\nT_HOSTS=", 15);
    memset(room + 15, 'h', CREDFILE_HOST_MAX + 1u);
    CHECK_EQ_I64(test, credkit_load_bytes(room, 15u + CREDFILE_HOST_MAX), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_hosts("T").host[0].len, CREDFILE_HOST_MAX);
    CHECK_EQ_I64(test, credkit_load_bytes(room, 16u + CREDFILE_HOST_MAX), CREDFILE_E_INVALID);
}

static void t_a_host_named_twice_is_refused(ctest_t *test) {
    CHECK(test, refused_as(test, "T=fake\nT_HOSTS=a.example,b.example,a.example\n", "2: T_HOSTS", " names a host twice"));
    CHECK_EQ_I64(test, credkit_load("T=fake\nT_HOSTS=a.example\nT_HOSTS=b.example\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 3: the key T_HOSTS is given twice"));
}

static void t_a_hosts_line_without_its_secret_is_refused(ctest_t *test) {
    static const char unbound[] = " binds a name that is not a secret of the file";
    CHECK(test, refused_as(test, "X_HOSTS=a.example\n", "1: X_HOSTS", unbound));
    CHECK(test, refused_as(test, "A=fake\nB_HOSTS=b.example\nC_HOSTS=c.example\n", "2: B_HOSTS", unbound));
    CHECK(test, refused_as(test, "F=fake\nF_HOSTS_HOSTS=a.example\nF_HOSTS=a.example\n", "2: F_HOSTS_HOSTS", unbound));
}

static void t_a_name_ending_in_hosts_is_always_a_hosts_line(ctest_t *test) {
    CHECK(test, refused_as(test, "EXAMPLE_HOSTS=Fake_Secret_Value\n", "1: EXAMPLE_HOSTS", bad_host));
    CHECK(test, credkit_why_hides("Fake_Secret_Value"));
    CHECK_EQ_I64(test, credkit_load("HOSTS=fake\nHOSTS_HOSTS=a.example\nXHOSTS=fake\n"), CREDFILE_OK);
    CHECK(test, credkit_value_is("HOSTS", "fake") && credkit_value_is("XHOSTS", "fake"));
    CHECK(test, credkit_hosts_are("HOSTS", "a.example"));
}

static void t_every_line_is_read_before_the_bindings_are_checked(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("X_HOSTS=a.example\nA=fake\r\n"), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 2: the line holds a carriage return; lines end "
                               "with LF alone"));
}

static void t_a_hosts_line_obeys_the_value_rules_first(ctest_t *test) {
    static const char nul[] = "T=fake\nT_HOSTS=a.example\0,,,,,\n";
    char *room = credkit_room();
    CHECK_EQ_I64(test, credkit_load_bytes(nul, sizeof nul - 1u), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 2: the value of T_HOSTS holds a NUL byte"));
    memcpy(room, "T=fake\nT_HOSTS=", 15);
    memset(room + 15, ',', CREDFILE_VALUE_MAX + 1u);
    CHECK_EQ_I64(test, credkit_load_bytes(room, 16u + CREDFILE_VALUE_MAX), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 2: the value of T_HOSTS is longer than 4096 bytes"));
}

static void t_hosts_lines_count_toward_the_48_keys(ctest_t *test) {
    char *room = credkit_room();
    size_t len = credkit_put_keys(room, CREDFILE_KEYS - 1u, "=fake\n");
    memcpy(room + len, "K0_HOSTS=a.example\n", 19);
    CHECK_EQ_I64(test, credkit_load_bytes(room, len + 19u), CREDFILE_OK);
    memcpy(room + len + 19u, "K1_HOSTS=a.example\n", 19);
    CHECK_EQ_I64(test, credkit_load_bytes(room, len + 38u), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 49: it has more than 48 keys"));
}

static void t_the_hosts_point_into_the_given_bytes(ctest_t *test) {
    credfile_hosts hosts;
    const char *room = credkit_room();
    CHECK_EQ_I64(test, credkit_load("S=fake\nS_HOSTS=a.example,b.example\n"), CREDFILE_OK);
    hosts = credkit_hosts("S");
    CHECK(test, hosts.host[0].ptr == room + 15 && hosts.host[1].ptr == room + 25);
    CHECK(test, hosts.host[2].ptr == NULL && hosts.host[2].len == 0);
    CHECK_EQ_U64(test, hosts_count("s"), 0);
}

CTEST_SUITE("credfile_hosts",
            {"a_secret_is_bound_to_the_hosts_of_its_hosts_line", t_a_secret_is_bound_to_the_hosts_of_its_hosts_line},
            {"the_hosts_line_may_come_before_its_secret", t_the_hosts_line_may_come_before_its_secret},
            {"a_hosts_line_is_never_a_secret", t_a_hosts_line_is_never_a_secret},
            {"a_secret_without_a_hosts_line_is_bound_to_no_host", t_a_secret_without_a_hosts_line_is_bound_to_no_host},
            {"four_hosts_are_the_limit_and_a_fifth_is_refused", t_four_hosts_are_the_limit_and_a_fifth_is_refused},
            {"an_empty_host_is_refused", t_an_empty_host_is_refused},
            {"a_host_follows_the_issuer_host_rule", t_a_host_follows_the_issuer_host_rule},
            {"a_host_named_twice_is_refused", t_a_host_named_twice_is_refused},
            {"a_hosts_line_without_its_secret_is_refused", t_a_hosts_line_without_its_secret_is_refused},
            {"a_name_ending_in_hosts_is_always_a_hosts_line", t_a_name_ending_in_hosts_is_always_a_hosts_line},
            {"every_line_is_read_before_the_bindings_are_checked", t_every_line_is_read_before_the_bindings_are_checked},
            {"a_hosts_line_obeys_the_value_rules_first", t_a_hosts_line_obeys_the_value_rules_first},
            {"hosts_lines_count_toward_the_48_keys", t_hosts_lines_count_toward_the_48_keys},
            {"the_hosts_point_into_the_given_bytes", t_the_hosts_point_into_the_given_bytes})
