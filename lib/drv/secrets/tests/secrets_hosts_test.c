#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"

static const char fixture[] = "ALPHA_KEY=fake-alpha-secret-1\n"
                              "ALPHA_KEY_HOSTS=api.example.com\n"
                              "BETA_TOKEN_HOSTS=pay.example.net,api.example.com,b-2.example.org,9.example\n"
                              "BETA_TOKEN=fake-beta-secret-2\n"
                              "GAMMA_LOCAL=fake-gamma-local-3\n"
                              "DELTA_ID=fake-delta-secret-4\n"
                              "DELTA_ID_HOSTS=delta.example\n"
                              "EPSILON_CONFIG=fake-epsilon-config-5\n";

typedef struct hosts_row {
    const char *name;
    const char *value;
    const char *hosts[SECRETS_HOSTS + 1];
} hosts_row;

static const hosts_row rows[] = {
    {"ALPHA_KEY", "fake-alpha-secret-1", {"api.example.com", NULL}},
    {"BETA_TOKEN", "fake-beta-secret-2", {"pay.example.net", "api.example.com", "b-2.example.org", "9.example", NULL}},
    {"GAMMA_LOCAL", "fake-gamma-local-3", {NULL}},
    {"DELTA_ID", "fake-delta-secret-4", {"delta.example", NULL}},
    {"EPSILON_CONFIG", "fake-epsilon-config-5", {NULL}},
};

static const char *const every_host[] = {"api.example.com", "pay.example.net", "b-2.example.org", "9.example",
                                         "delta.example",   "other.example",   "example.com",     "api.example.net",
                                         "a",               "fake-alpha-secret-1"};

enum { ROW_COUNT = sizeof rows / sizeof rows[0], HOST_COUNT = sizeof every_host / sizeof every_host[0] };

static bool binds(const hosts_row *row, const char *host) {
    for (size_t index = 0; row->hosts[index] != NULL; index++) {
        if (strcmp(row->hosts[index], host) == 0) {
            return true;
        }
    }
    return false;
}

static bool lookup_agrees(const hosts_row *row, const char *host) {
    core_str_t got = kit_for_host(row->name, host);
    return binds(row, host) ? kit_is(got, row->value) : kit_empty(got);
}

static void t_every_secret_reaches_exactly_its_bound_hosts(ctest_t *test) {
    size_t given = 0;
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    for (size_t row = 0; row < ROW_COUNT; row++) {
        for (size_t host = 0; host < HOST_COUNT; host++) {
            CHECK(test, lookup_agrees(&rows[row], every_host[host]));
            given += binds(&rows[row], every_host[host]) ? 1u : 0u;
        }
    }
    CHECK_EQ_U64(test, given, 6);
}

static void t_a_secret_without_a_host_line_is_never_given_to_any_host(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    for (size_t host = 0; host < HOST_COUNT; host++) {
        CHECK(test, kit_empty(kit_for_host("GAMMA_LOCAL", every_host[host])));
        CHECK(test, kit_empty(kit_for_host("EPSILON_CONFIG", every_host[host])));
    }
    CHECK(test, kit_empty(kit_for_host("GAMMA_LOCAL", "")));
}

static void t_local_gives_only_secrets_without_a_host_line(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    for (size_t row = 0; row < ROW_COUNT; row++) {
        core_str_t got = kit_local(rows[row].name);
        CHECK(test, rows[row].hosts[0] == NULL ? kit_is(got, rows[row].value) : kit_empty(got));
    }
    CHECK(test, kit_empty(kit_local("ALPHA_KEY_HOSTS")) && kit_empty(kit_local("MISSING")) && kit_empty(kit_local("")));
}

static void t_host_case_is_ignored_for_ascii_only(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK(test, kit_is(kit_for_host("ALPHA_KEY", "API.EXAMPLE.COM"), "fake-alpha-secret-1"));
    CHECK(test, kit_is(kit_for_host("BETA_TOKEN", "Pay.Example.Net"), "fake-beta-secret-2"));
    CHECK(test, kit_is(kit_for_host("BETA_TOKEN", "B-2.EXAMPLE.ORG"), "fake-beta-secret-2"));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "\xc1pi.example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "\xe1pi.example.com")));
    CHECK(test, kit_empty(kit_for_host("DELTA_ID", "delta\x0e" "example")));
}

static void t_a_trailing_dot_is_another_host(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com.")));
    CHECK(test, kit_empty(kit_for_host("DELTA_ID", "delta.example.")));
    CHECK(test, kit_empty(kit_for_host("DELTA_ID", ".delta.example")));
}

static void t_a_port_is_another_host(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com:443")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com:")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "https://api.example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com/")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "user@api.example.com")));
}

static void t_a_subdomain_or_parent_is_another_host(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "x.api.example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.co")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.comm")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "pi.example.com")));
    CHECK(test, kit_empty(kit_for_host("BETA_TOKEN", "pay.example.net,api.example.com")));
}

static void t_an_empty_host_gets_nothing(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "")));
    CHECK(test, kit_empty(secrets_for_host(kit_store(), kit_view("ALPHA_KEY"), (core_str_t){NULL, 0})));
    CHECK(test, kit_empty(secrets_for_host(kit_store(), kit_view("ALPHA_KEY"), (core_str_t){"api.example.com", 0})));
}

static void t_a_host_longer_than_253_bytes_gets_nothing(ctest_t *test) {
    char *room = kit_room();
    char host[CREDFILE_HOST_MAX + 2] = {0};
    memset(host, 'h', CREDFILE_HOST_MAX);
    memcpy(room, "LONG=fake-long-host\nLONG_HOSTS=", 31);
    memcpy(room + 31, host, CREDFILE_HOST_MAX);
    CHECK_EQ_I64(test, kit_load_bytes(room, 31u + CREDFILE_HOST_MAX), SECRETS_OK);
    CHECK(test, kit_is(kit_for_host("LONG", host), "fake-long-host"));
    host[CREDFILE_HOST_MAX] = 'h';
    CHECK(test, kit_empty(kit_for_host("LONG", host)));
    host[CREDFILE_HOST_MAX - 1u] = '\0';
    CHECK(test, kit_empty(kit_for_host("LONG", host)));
}

static void t_a_host_with_a_nul_or_control_byte_gets_nothing(ctest_t *test) {
    static const char with_nul[] = "api.example.com\0";
    static const char inner_nul[] = "api.example\0com";
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK(test, kit_empty(secrets_for_host(kit_store(), kit_view("ALPHA_KEY"), (core_str_t){with_nul, 16})));
    CHECK(test, kit_empty(secrets_for_host(kit_store(), kit_view("ALPHA_KEY"), (core_str_t){inner_nul, 15})));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com\n")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "\tapi.example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com\r")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", " api.example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com\x7f")));
}

static void t_an_internationalised_name_matches_only_its_ascii_form(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("IDN=fake-idn-secret\nIDN_HOSTS=xn--bcher-kva.example\n"), SECRETS_OK);
    CHECK(test, kit_is(kit_for_host("IDN", "xn--bcher-kva.example"), "fake-idn-secret"));
    CHECK(test, kit_is(kit_for_host("IDN", "XN--BCHER-KVA.EXAMPLE"), "fake-idn-secret"));
    CHECK(test, kit_empty(kit_for_host("IDN", "b\xc3\xbc" "cher.example")));
    CHECK(test, kit_empty(kit_for_host("IDN", "B\xc3\x9c" "CHER.EXAMPLE")));
    CHECK_EQ_I64(test, kit_load("IDN=fake-idn-secret\nIDN_HOSTS=b\xc3\xbc" "cher.example\n"), SECRETS_E_FILE);
    CHECK(test, kit_store_zero());
}

static void t_names_are_matched_byte_for_byte(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK(test, kit_empty(kit_for_host("alpha_key", "api.example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KE", "api.example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY_", "api.example.com")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY_HOSTS", "api.example.com")));
    CHECK(test, kit_empty(kit_for_host("", "api.example.com")));
    CHECK(test, kit_empty(secrets_for_host(kit_store(), (core_str_t){NULL, 9}, kit_view("api.example.com"))));
    CHECK(test, kit_empty(secrets_local(kit_store(), (core_str_t){NULL, 11})));
}

static void t_two_secrets_with_one_name_refuse_the_file(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("TWIN=fake-twin-one\nTWIN_HOSTS=a.example\nTWIN=fake-twin-two\n"), SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 3: the key TWIN is given twice"));
    CHECK(test, kit_store_zero() && kit_empty(kit_for_host("TWIN", "a.example")));
}

static void t_a_host_line_for_a_missing_secret_refuses_the_file(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("REAL=fake-real\nREAL_HOSTS=a.example\nGHOST_HOSTS=a.example\n"), SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 3: GHOST_HOSTS binds a name that is not a secret of "
                           "the file"));
    CHECK(test, kit_store_zero() && kit_empty(kit_for_host("REAL", "a.example")));
}

static void t_a_repeated_host_line_refuses_the_file(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("REAL=fake-real\nREAL_HOSTS=a.example\nREAL_HOSTS=b.example\n"), SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 3: the key REAL_HOSTS is given twice"));
    CHECK(test, kit_store_zero() && kit_empty(kit_for_host("REAL", "b.example")));
}

static void t_four_hosts_per_secret_are_kept_and_a_fifth_refuses_the_file(ctest_t *test) {
    static const char *const four[] = {"a.example", "b.example", "c.example", "d.example"};
    CHECK_EQ_I64(test, kit_load("WIDE=fake-wide\nWIDE_HOSTS=a.example,b.example,c.example,d.example\n"), SECRETS_OK);
    for (size_t index = 0; index < sizeof four / sizeof four[0]; index++) {
        CHECK(test, kit_is(kit_for_host("WIDE", four[index]), "fake-wide"));
    }
    CHECK(test, kit_empty(kit_for_host("WIDE", "e.example")));
    CHECK_EQ_I64(test, kit_load("WIDE=fake-wide\nWIDE_HOSTS=a.example,b.example,c.example,d.example,e.example\n"),
                 SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 2: WIDE_HOSTS names more than 4 hosts"));
    CHECK(test, kit_store_zero() && kit_empty(kit_for_host("WIDE", "a.example")));
}

CTEST_SUITE("secrets_hosts",
            {"two_secrets_with_one_name_refuse_the_file", t_two_secrets_with_one_name_refuse_the_file},
            {"a_host_line_for_a_missing_secret_refuses_the_file", t_a_host_line_for_a_missing_secret_refuses_the_file},
            {"a_repeated_host_line_refuses_the_file", t_a_repeated_host_line_refuses_the_file},
            {"four_hosts_per_secret_are_kept_and_a_fifth_refuses_the_file",
             t_four_hosts_per_secret_are_kept_and_a_fifth_refuses_the_file},
            {"every_secret_reaches_exactly_its_bound_hosts", t_every_secret_reaches_exactly_its_bound_hosts},
            {"a_secret_without_a_host_line_is_never_given_to_any_host",
             t_a_secret_without_a_host_line_is_never_given_to_any_host},
            {"local_gives_only_secrets_without_a_host_line", t_local_gives_only_secrets_without_a_host_line},
            {"host_case_is_ignored_for_ascii_only", t_host_case_is_ignored_for_ascii_only},
            {"a_trailing_dot_is_another_host", t_a_trailing_dot_is_another_host},
            {"a_port_is_another_host", t_a_port_is_another_host},
            {"a_subdomain_or_parent_is_another_host", t_a_subdomain_or_parent_is_another_host},
            {"an_empty_host_gets_nothing", t_an_empty_host_gets_nothing},
            {"a_host_longer_than_253_bytes_gets_nothing", t_a_host_longer_than_253_bytes_gets_nothing},
            {"a_host_with_a_nul_or_control_byte_gets_nothing", t_a_host_with_a_nul_or_control_byte_gets_nothing},
            {"an_internationalised_name_matches_only_its_ascii_form",
             t_an_internationalised_name_matches_only_its_ascii_form},
            {"names_are_matched_byte_for_byte", t_names_are_matched_byte_for_byte})
