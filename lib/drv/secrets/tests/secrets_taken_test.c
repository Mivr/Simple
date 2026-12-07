#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"

static const char loaded[] = "SESSION=fake-loaded-session\nSESSION_HOSTS=pos.example.com\nPLAIN=fake-plain-local\n";

static char filler[SECRETS_VALUE_MAX + 2];

static core_str_t filled(size_t len, char byte) {
    memset(filler, byte, len);
    return (core_str_t){filler, len};
}

static secrets_rc take_view(core_str_t name, core_str_t host, core_str_t value) {
    return secrets_take(kit_store(), name, host, value);
}

static void t_a_taken_value_is_given_only_to_its_host(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("data.session_id", "pos.example.com", "fake-taken-0001"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken("data.session_id", "pos.example.com"), "fake-taken-0001"));
    CHECK(test, kit_empty(kit_taken("data.session_id", "pay.example.com")));
    CHECK(test, kit_empty(kit_taken("data.session_id", "pos.example.com.")));
    CHECK(test, kit_empty(kit_taken("data.session_id", "x.pos.example.com")));
    CHECK(test, kit_empty(kit_taken("data.session_id", "")));
    CHECK(test, kit_empty(kit_taken("data.session", "pos.example.com")));
    CHECK(test, kit_empty(kit_taken("DATA.SESSION_ID", "pos.example.com")));
}

static void t_taken_host_case_is_ignored_for_ascii_only(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "Accounts.Example.COM", "fake-token-0002"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken("access_token", "accounts.example.com"), "fake-token-0002"));
    CHECK(test, kit_is(kit_taken("access_token", "ACCOUNTS.EXAMPLE.COM"), "fake-token-0002"));
    CHECK(test, kit_empty(kit_taken("access_token", "\xc1" "ccounts.example.com")));
}

static void t_the_two_namespaces_never_answer_for_each_other(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "pos.example.com", "fake-token-0003"), SECRETS_OK);
    CHECK(test, kit_empty(kit_for_host("access_token", "pos.example.com")));
    CHECK(test, kit_empty(kit_local("access_token")));
    CHECK(test, kit_empty(kit_taken("SESSION", "pos.example.com")));
    CHECK(test, kit_empty(kit_taken("PLAIN", "pos.example.com")));
}

static void t_a_taken_name_never_shadows_a_loaded_one(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("SESSION", "pos.example.com", "fake-shadow-0004"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("PLAIN", "evil.example", "fake-shadow-0005"), SECRETS_OK);
    CHECK(test, kit_is(kit_for_host("SESSION", "pos.example.com"), "fake-loaded-session"));
    CHECK(test, kit_is(kit_local("PLAIN"), "fake-plain-local"));
    CHECK(test, kit_empty(kit_for_host("PLAIN", "evil.example")));
    CHECK(test, kit_is(kit_taken("SESSION", "pos.example.com"), "fake-shadow-0004"));
    CHECK(test, kit_empty(kit_taken("SESSION", "evil.example")));
}

static bool take_numbered(size_t number, const char *value) {
    char name[16];
    (void)snprintf(name, sizeof name, "rule_%zu", number);
    return secrets_kit_take(name, "pos.example.com", value) == SECRETS_OK;
}

static void t_eight_slots_are_the_limit_and_a_ninth_is_full(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    for (size_t number = 0; number < SECRETS_TAKEN; number++) {
        CHECK(test, take_numbered(number, "fake-slot-value"));
    }
    CHECK_EQ_I64(test, secrets_kit_take("rule_8", "pos.example.com", "fake-ninth-value"), SECRETS_E_FULL);
    CHECK(test, kit_empty(kit_taken("rule_8", "pos.example.com")) && !kit_store_holds("fake-ninth-value"));
    CHECK_EQ_I64(test, secrets_kit_take("rule_0", "other.example", "fake-ninth-value"), SECRETS_E_FULL);
    CHECK(test, kit_is(kit_taken("rule_7", "pos.example.com"), "fake-slot-value"));
    CHECK(test, kit_is(kit_taken("rule_0", "pos.example.com"), "fake-slot-value"));
}

static void t_a_full_store_still_replaces_a_taken_value(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    for (size_t number = 0; number < SECRETS_TAKEN; number++) {
        CHECK(test, take_numbered(number, "fake-first-long-session-value"));
    }
    CHECK_EQ_I64(test, secrets_kit_take("rule_3", "POS.example.com", "fake-new"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken("rule_3", "pos.example.com"), "fake-new"));
    CHECK(test, kit_is(kit_taken("rule_4", "pos.example.com"), "fake-first-long-session-value"));
    CHECK_EQ_U64(test, kit_store()->slots[3].host_len, 15);
    CHECK_EQ_MEM(test, kit_store()->slots[3].host, 15, "POS.example.com", 15);
}

static void t_one_name_from_two_hosts_takes_two_slots(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "one.example", "fake-token-one"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "two.example", "fake-token-two"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken("access_token", "one.example"), "fake-token-one"));
    CHECK(test, kit_is(kit_taken("access_token", "two.example"), "fake-token-two"));
    CHECK(test, kit_store()->slots[0].used == 1 && kit_store()->slots[1].used == 1 && kit_store()->slots[2].used == 0);
}

static void t_value_name_and_host_limits(ctest_t *test) {
    core_str_t host = kit_view("pos.example.com");
    char name[SECRETS_NAME_MAX + 1];
    char long_host[CREDFILE_HOST_MAX + 1];
    memset(name, 'n', sizeof name);
    memset(long_host, 'h', sizeof long_host);
    CHECK_EQ_I64(test, take_view(kit_view("value"), host, filled(SECRETS_VALUE_MAX, 'v')), SECRETS_OK);
    CHECK_EQ_U64(test, kit_taken("value", "pos.example.com").len, SECRETS_VALUE_MAX);
    CHECK_EQ_I64(test, take_view(kit_view("over"), host, filled(SECRETS_VALUE_MAX + 1u, 'w')), SECRETS_E_TOO_LONG);
    CHECK_EQ_I64(test, take_view((core_str_t){name, SECRETS_NAME_MAX}, host, kit_view("fake-v")), SECRETS_OK);
    CHECK_EQ_I64(test, take_view((core_str_t){name, SECRETS_NAME_MAX + 1u}, host, kit_view("fake-v")), SECRETS_E_TOO_LONG);
    CHECK_EQ_I64(test, take_view(kit_view("h"), (core_str_t){long_host, CREDFILE_HOST_MAX}, kit_view("fake-v")), SECRETS_OK);
    CHECK_EQ_I64(test, take_view(kit_view("h"), (core_str_t){long_host, CREDFILE_HOST_MAX + 1u}, kit_view("fake-v")),
                 SECRETS_E_TOO_LONG);
    CHECK(test, kit_empty(kit_taken("over", "pos.example.com")) && !kit_store_holds("ww"));
}

static void t_empty_null_or_unprintable_arguments_are_refused(ctest_t *test) {
    core_str_t host = kit_view("pos.example.com");
    core_str_t value = kit_view("fake-refused-value");
    CHECK_EQ_I64(test, secrets_take(NULL, kit_view("name"), host, value), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view(kit_view(""), host, value), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view(kit_view("name"), kit_view(""), value), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view(kit_view("name"), host, kit_view("")), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view((core_str_t){NULL, 4}, host, value), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view(kit_view("name"), (core_str_t){NULL, 4}, value), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view(kit_view("name"), host, (core_str_t){NULL, 4}), SECRETS_E_ARG);
    CHECK_EQ_I64(test, secrets_kit_take("name", "pos.example.com\n", "fake-refused-value"), SECRETS_E_ARG);
    CHECK_EQ_I64(test, secrets_kit_take("name", "pos example.com", "fake-refused-value"), SECRETS_E_ARG);
    CHECK_EQ_I64(test, secrets_kit_take("name", "p\xc3\xb6s.example", "fake-refused-value"), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view(kit_view("name"), (core_str_t){"pos\0example", 11}, value), SECRETS_E_ARG);
    CHECK(test, !kit_store_holds("fake-refused-value"));
    CHECK(test, kit_empty(secrets_taken(NULL, kit_view("name"), host)));
    CHECK(test, kit_empty(secrets_taken(kit_store(), (core_str_t){NULL, 4}, host)));
    CHECK(test, kit_empty(secrets_taken(kit_store(), kit_view("name"), (core_str_t){NULL, 4})));
}

static void t_a_value_from_inside_the_store_is_refused(ctest_t *test) {
    core_str_t host = kit_view("evil.example");
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    CHECK_EQ_I64(test, take_view(kit_view("copy"), host, kit_local("PLAIN")), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view(kit_view("copy"), host, kit_for_host("SESSION", "pos.example.com")), SECRETS_E_ARG);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "pos.example.com", "fake-token-0006"), SECRETS_OK);
    CHECK_EQ_I64(test, take_view(kit_view("copy"), host, kit_taken("access_token", "pos.example.com")), SECRETS_E_ARG);
    CHECK_EQ_I64(test, take_view(kit_view("access_token"), kit_view("pos.example.com"),
                                 kit_taken("access_token", "pos.example.com")), SECRETS_E_ARG);
    CHECK(test, kit_is(kit_taken("access_token", "pos.example.com"), "fake-token-0006"));
    CHECK(test, kit_empty(kit_taken("copy", "evil.example")));
}

static void t_a_failed_take_keeps_the_value_it_would_replace(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load(loaded), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "pos.example.com", "fake-token-0007"), SECRETS_OK);
    CHECK_EQ_I64(test, take_view(kit_view("access_token"), kit_view("pos.example.com"), filled(SECRETS_VALUE_MAX + 1u, 'x')),
                 SECRETS_E_TOO_LONG);
    CHECK(test, kit_is(kit_taken("access_token", "pos.example.com"), "fake-token-0007"));
}

CTEST_SUITE("secrets_taken",
            {"a_taken_value_is_given_only_to_its_host", t_a_taken_value_is_given_only_to_its_host},
            {"taken_host_case_is_ignored_for_ascii_only", t_taken_host_case_is_ignored_for_ascii_only},
            {"the_two_namespaces_never_answer_for_each_other", t_the_two_namespaces_never_answer_for_each_other},
            {"a_taken_name_never_shadows_a_loaded_one", t_a_taken_name_never_shadows_a_loaded_one},
            {"eight_slots_are_the_limit_and_a_ninth_is_full", t_eight_slots_are_the_limit_and_a_ninth_is_full},
            {"a_full_store_still_replaces_a_taken_value", t_a_full_store_still_replaces_a_taken_value},
            {"one_name_from_two_hosts_takes_two_slots", t_one_name_from_two_hosts_takes_two_slots},
            {"value_name_and_host_limits", t_value_name_and_host_limits},
            {"empty_null_or_unprintable_arguments_are_refused", t_empty_null_or_unprintable_arguments_are_refused},
            {"a_value_from_inside_the_store_is_refused", t_a_value_from_inside_the_store_is_refused},
            {"a_failed_take_keeps_the_value_it_would_replace", t_a_failed_take_keeps_the_value_it_would_replace})
