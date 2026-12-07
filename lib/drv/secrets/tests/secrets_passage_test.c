#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"

static const char passage_file[] = "VENDOR_KEY=fake-vendor-key-01\n"
                                   "VENDOR_KEY_HOSTS=login.example\n"
                                   "VENDOR_TAKEN_HOSTS=login.example,api.example\n"
                                   "LOCAL_VALUE=fake-local-value-02\n";

static const char plain_file[] = "VENDOR_KEY=fake-vendor-key-01\n"
                                 "VENDOR_KEY_HOSTS=login.example\n"
                                 "LOCAL_VALUE=fake-local-value-02\n";

static const char token[] = "fake-token-value-0001";

static bool loaded_and_taken(const char *file) {
    return kit_load(file) == SECRETS_OK && secrets_kit_take("access_token", "login.example", token) == SECRETS_OK;
}

static void t_a_taken_value_reaches_a_host_the_file_names(ctest_t *test) {
    CHECK(test, loaded_and_taken(passage_file));
    CHECK(test, kit_is(kit_taken_for("access_token", "api.example"), token));
    CHECK(test, kit_is(kit_taken_for("access_token", "API.Example"), token));
    CHECK(test, kit_is(kit_taken_for("access_token", "login.example"), token));
    CHECK(test, kit_taken_for("access_token", "api.example").ptr == kit_taken("access_token", "login.example").ptr);
    CHECK(test, kit_empty(kit_taken("access_token", "api.example")));
    CHECK(test, kit_empty(kit_taken_for("refresh_token", "api.example")));
    CHECK(test, kit_empty(kit_taken_for("ACCESS_TOKEN", "api.example")));
}

static bool no_unnamed_host_gets_it(void) {
    static const char *const unnamed[] = {"other.example", "api.example.", ".api.example", "x.api.example", "example",
                                          "api.exampl",    "api.example:443", "https://api.example", ""};
    for (size_t index = 0; index < sizeof unnamed / sizeof unnamed[0]; index++) {
        if (!kit_empty(kit_taken_for("access_token", unnamed[index]))) {
            return false;
        }
    }
    return true;
}

static bool null_views_get_nothing(void) {
    core_str_t name = kit_view("access_token");
    core_str_t host = kit_view("api.example");
    if (!kit_empty(secrets_taken_for_host(kit_store(), name, (core_str_t){NULL, 0}))) {
        return false;
    }
    if (!kit_empty(secrets_taken_for_host(kit_store(), name, (core_str_t){NULL, 3}))) {
        return false;
    }
    return kit_empty(secrets_taken_for_host(kit_store(), (core_str_t){NULL, 3}, host)) &&
           kit_empty(secrets_taken_for_host(NULL, name, host));
}

static void t_a_taken_value_is_not_sent_to_an_unnamed_host(ctest_t *test) {
    CHECK(test, loaded_and_taken(passage_file));
    CHECK(test, no_unnamed_host_gets_it());
    CHECK(test, null_views_get_nothing());
    CHECK(test, loaded_and_taken(plain_file));
    CHECK(test, kit_empty(kit_taken_for("access_token", "api.example")));
    CHECK(test, kit_is(kit_taken_for("access_token", "login.example"), token));
}

static void t_the_passage_is_one_way_from_the_taking_host(ctest_t *test) {
    static const char *const at_login[] = {"fake-vendor-key-01", NULL};
    static const char *const at_api[] = {"fake-api-token-0002", NULL};
    CHECK_EQ_I64(test, kit_load(passage_file), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "api.example", "fake-api-token-0002"), SECRETS_OK);
    CHECK(test, kit_empty(kit_taken_for("access_token", "login.example")));
    CHECK(test, kit_is(kit_taken_for("access_token", "api.example"), "fake-api-token-0002"));
    CHECK(test, kit_walk_is("login.example", at_login));
    CHECK(test, kit_walk_is("api.example", at_api));
}

static bool configured_stays_bound(void) {
    if (!kit_is(kit_for_host("VENDOR_KEY", "login.example"), "fake-vendor-key-01")) {
        return false;
    }
    return kit_empty(kit_for_host("VENDOR_KEY", "api.example")) && kit_empty(kit_for_host("LOCAL_VALUE", "api.example"));
}

static bool configured_never_taken(void) {
    if (!kit_empty(kit_taken_for("VENDOR_KEY", "api.example")) || !kit_empty(kit_taken_for("VENDOR_KEY", "login.example"))) {
        return false;
    }
    return kit_empty(kit_taken_for("LOCAL_VALUE", "api.example")) && kit_empty(kit_for_host("access_token", "api.example"));
}

static bool passage_names_are_no_secrets(void) {
    if (!kit_empty(kit_for_host("VENDOR_TAKEN", "api.example")) || !kit_empty(kit_local("VENDOR_TAKEN"))) {
        return false;
    }
    return kit_empty(kit_for_host("VENDOR_TAKEN_HOSTS", "api.example")) && kit_empty(kit_local("VENDOR_TAKEN_HOSTS"));
}

static void t_a_configured_secret_gains_no_host_by_a_passage(ctest_t *test) {
    CHECK(test, loaded_and_taken(passage_file));
    CHECK(test, configured_stays_bound());
    CHECK(test, configured_never_taken());
    CHECK(test, passage_names_are_no_secrets());
    CHECK_EQ_I64(test, secrets_kit_take("VENDOR_KEY", "login.example", "fake-taken-under-a-file-name"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken_for("VENDOR_KEY", "api.example"), "fake-taken-under-a-file-name"));
    CHECK(test, configured_stays_bound());
}

static bool passed(void) { return kit_is(kit_taken_for("access_token", "api.example"), token); }

static bool nothing_passed(void) {
    return kit_empty(kit_taken_for("access_token", "api.example")) && kit_empty(secrets_kit_walk("api.example", 0));
}

static bool a_reload_drops_them(void) {
    if (!loaded_and_taken(passage_file) || !passed()) {
        return false;
    }
    return kit_load(passage_file) == SECRETS_OK && nothing_passed() && !kit_store_holds(token);
}

static bool a_file_without_the_passage_drops_them(void) {
    if (!loaded_and_taken(passage_file) || !passed()) {
        return false;
    }
    return loaded_and_taken(plain_file) && nothing_passed();
}

static bool a_forget_drops_them(void) {
    if (!loaded_and_taken(passage_file)) {
        return false;
    }
    secrets_forget(kit_store());
    return nothing_passed() && kit_store_zero();
}

static bool a_refused_file_drops_them(void) {
    if (!loaded_and_taken(passage_file)) {
        return false;
    }
    return kit_load("A=1\r\n") == SECRETS_E_FILE && nothing_passed() && kit_store_zero();
}

static void t_a_reload_forgets_the_passages_with_the_values(ctest_t *test) {
    CHECK(test, a_reload_drops_them());
    CHECK(test, loaded_and_taken(passage_file));
    CHECK(test, passed());
    CHECK(test, a_file_without_the_passage_drops_them());
    CHECK(test, a_forget_drops_them());
    CHECK(test, a_refused_file_drops_them());
}

static void t_the_echo_search_covers_a_value_filled_at_the_second_host(ctest_t *test) {
    static const char *const at_login[] = {"fake-vendor-key-01", token, NULL};
    static const char *const at_api[] = {token, NULL};
    static const char *const nowhere[] = {NULL};
    CHECK(test, loaded_and_taken(passage_file));
    CHECK(test, kit_walk_is("login.example", at_login));
    CHECK(test, kit_walk_is("api.example", at_api));
    CHECK(test, kit_walk_is("API.EXAMPLE", at_api));
    CHECK(test, kit_walk_is("other.example", nowhere));
    CHECK(test, secrets_kit_walk("api.example", 0).ptr == kit_taken_for("access_token", "api.example").ptr);
    CHECK(test, kit_empty(secrets_kit_walk("api.example", UINT16_MAX)));
    CHECK(test, loaded_and_taken(plain_file));
    CHECK(test, kit_walk_is("api.example", nowhere));
}

static void t_the_value_taken_at_the_asked_host_comes_first(ctest_t *test) {
    static const char *const at_api[] = {"fake-own-token-0003", NULL};
    static const char *const both[] = {"fake-own-token-0003", "fake-other-name-0004", NULL};
    CHECK(test, loaded_and_taken(passage_file));
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "api.example", "fake-own-token-0003"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken_for("access_token", "api.example"), "fake-own-token-0003"));
    CHECK(test, kit_is(kit_taken_for("access_token", "login.example"), token));
    CHECK(test, kit_walk_is("api.example", at_api));
    CHECK_EQ_I64(test, secrets_kit_take("session", "login.example", "fake-other-name-0004"), SECRETS_OK);
    CHECK(test, kit_walk_is("api.example", both));
}

static void t_passages_do_not_chain(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=two.example,three.example\n"),
                 SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "one.example", "fake-chain-value-1"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken_for("access_token", "two.example"), "fake-chain-value-1"));
    CHECK(test, kit_empty(kit_taken_for("access_token", "three.example")));
    CHECK(test, kit_empty(secrets_kit_walk("three.example", 0)));
    CHECK_EQ_I64(test, secrets_kit_take("session", "two.example", "fake-chain-value-2"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken_for("session", "three.example"), "fake-chain-value-2"));
    CHECK(test, kit_empty(kit_taken_for("session", "one.example")));
}

static void t_the_load_refuses_passages_that_would_make_a_lookup_ambiguous(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=three.example,two.example\n"),
                 SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 2: B_TAKEN_HOSTS passes to a host that an earlier "
                           "passage passes to"));
    CHECK(test, kit_store_zero());
    CHECK_EQ_I64(test, kit_load("A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=one.example,three.example\n"),
                 SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 2: B_TAKEN_HOSTS takes from a host that an earlier "
                           "passage takes from"));
    CHECK(test, kit_store_zero());
}

CTEST_SUITE("secrets_passage",
            {"a_taken_value_reaches_a_host_the_file_names", t_a_taken_value_reaches_a_host_the_file_names},
            {"a_taken_value_is_not_sent_to_an_unnamed_host", t_a_taken_value_is_not_sent_to_an_unnamed_host},
            {"the_passage_is_one_way_from_the_taking_host", t_the_passage_is_one_way_from_the_taking_host},
            {"a_configured_secret_gains_no_host_by_a_passage", t_a_configured_secret_gains_no_host_by_a_passage},
            {"a_reload_forgets_the_passages_with_the_values", t_a_reload_forgets_the_passages_with_the_values},
            {"the_echo_search_covers_a_value_filled_at_the_second_host",
             t_the_echo_search_covers_a_value_filled_at_the_second_host},
            {"the_value_taken_at_the_asked_host_comes_first", t_the_value_taken_at_the_asked_host_comes_first},
            {"passages_do_not_chain", t_passages_do_not_chain},
            {"the_load_refuses_passages_that_would_make_a_lookup_ambiguous",
             t_the_load_refuses_passages_that_would_make_a_lookup_ambiguous})
