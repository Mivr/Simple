#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"

enum { FULL_CONFIGURED = SECRETS_KEYS / 2, FULL_HELD = FULL_CONFIGURED + SECRETS_TAKEN, VALUE_ROOM = 32, LONG_HOST = 300, HOST_LOOKUPS = 3 };

static const char fixture[] = "ALPHA_KEY=fake-alpha-secret-1\n"
                              "ALPHA_KEY_HOSTS=api.example.com\n"
                              "BETA_TOKEN=fake-beta-secret-2\n"
                              "BETA_TOKEN_HOSTS=api.example.com\n"
                              "ACCESS_LOCAL=fake-access-local-3\n";

typedef struct host_case {
    core_str_t host;
    size_t count;
} host_case;

static char long_host[LONG_HOST];

static core_str_t view_of(const char *bytes, size_t length) {
    return (core_str_t){bytes, length};
}

static size_t add_found(core_str_t *found, size_t count, core_str_t view) {
    if (view.len == 0 || count >= HOST_LOOKUPS) {
        return count;
    }
    found[count] = view;
    return count + 1;
}

static size_t lookups_for(core_str_t host, core_str_t *found) {
    size_t count = add_found(found, 0, secrets_for_host(kit_store(), kit_view("ALPHA_KEY"), host));
    count = add_found(found, count, secrets_for_host(kit_store(), kit_view("LONG"), host));
    return add_found(found, count, secrets_taken(kit_store(), kit_view("access_token"), host));
}

static bool walks(core_str_t host, size_t count) {
    core_str_t found[HOST_LOOKUPS];
    if (lookups_for(host, found) != count) {
        return false;
    }
    for (size_t position = 0; position < count; position++) {
        core_str_t got = secrets_for_host_at(kit_store(), host, (uint16_t)position);
        if (!kit_inside_store(got) || got.ptr != found[position].ptr || got.len != found[position].len) {
            return false;
        }
    }
    return kit_empty(secrets_for_host_at(kit_store(), host, (uint16_t)count));
}

static secrets_rc load_long_host_file(void) {
    static const char lead[] = "ALPHA_KEY=fake-alpha-secret-1\nALPHA_KEY_HOSTS=api.example.com\nLONG=fake-long-host\nLONG_HOSTS=";
    char *room = kit_room();
    memset(long_host, 'h', sizeof long_host);
    memcpy(room, lead, sizeof lead - 1);
    memcpy(room + sizeof lead - 1, long_host, CREDFILE_HOST_MAX);
    return kit_load_bytes(room, sizeof lead - 1 + CREDFILE_HOST_MAX);
}

static void t_the_host_comparison_is_the_lookups(ctest_t *test) {
    host_case cases[] = {
        {kit_view("api.example.com"), 2},         {kit_view("API.Example.COM"), 2},     {kit_view(""), 0},
        {view_of(NULL, 0), 0},                    {view_of(NULL, 15), 0},               {kit_view("api.example.com."), 0},
        {kit_view("api.example.com:443"), 0},     {kit_view("api.example.com\n"), 0},   {view_of("api.example\0com", 15), 0},
        {kit_view("api\x01" "example.com"), 0},   {view_of(long_host, CREDFILE_HOST_MAX), 1},
        {view_of(long_host, CREDFILE_HOST_MAX + 1), 0},                                 {view_of(long_host, LONG_HOST), 0},
    };
    CHECK_EQ_I64(test, load_long_host_file(), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "Api.Example.com", "fake-token-0001"), SECRETS_OK);
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, walks(cases[index].host, cases[index].count));
    }
    memset(long_host, 'H', CREDFILE_HOST_MAX);
    CHECK(test, walks(view_of(long_host, CREDFILE_HOST_MAX), 1));
}

static void t_a_take_or_a_load_changes_the_list(ctest_t *test) {
    static const char *const loaded[] = {"fake-alpha-secret-1", "fake-beta-secret-2", NULL};
    static const char *const taken[] = {"fake-alpha-secret-1", "fake-beta-secret-2", "fake-token-0001", NULL};
    static const char *const reloaded[] = {"fake-omega-6", NULL};
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK(test, kit_walk_is("api.example.com", loaded));
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "api.example.com", "fake-token-0001"), SECRETS_OK);
    CHECK(test, kit_walk_is("api.example.com", taken));
    CHECK_EQ_I64(test, kit_load("OMEGA=fake-omega-6\nOMEGA_HOSTS=api.example.com\n"), SECRETS_OK);
    CHECK(test, kit_walk_is("api.example.com", reloaded));
}

static void t_a_replaced_taken_value_is_walked_with_its_new_value(ctest_t *test) {
    static const char *const replaced[] = {"fake-alpha-secret-1", "fake-beta-secret-2", "fake-token-new-0003",
                                           "fake-session-0002", NULL};
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "api.example.com", "fake-token-old-0001"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("session", "api.example.com", "fake-session-0002"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "API.example.com", "fake-token-new-0003"), SECRETS_OK);
    CHECK(test, kit_walk_is("api.example.com", replaced));
    CHECK(test, !kit_store_holds("fake-token-old"));
}

static void t_nothing_is_walked_after_a_forget_or_a_failed_load(ctest_t *test) {
    static const char *const none[] = {NULL};
    CHECK(test, kit_walk_is("api.example.com", none));
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "api.example.com", "fake-token-0001"), SECRETS_OK);
    secrets_forget(kit_store());
    CHECK(test, kit_walk_is("api.example.com", none));
    CHECK_EQ_I64(test, kit_load(fixture), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "api.example.com", "fake-token-0001"), SECRETS_OK);
    CHECK_EQ_I64(test, kit_load("ALPHA_KEY=fake-alpha-secret-1\r\n"), SECRETS_E_FILE);
    CHECK(test, kit_walk_is("api.example.com", none) && kit_store_zero());
    CHECK_EQ_I64(test, kit_load_named(kit_view("missing-file")), SECRETS_E_FILE);
    CHECK(test, kit_walk_is("api.example.com", none));
}

static secrets_rc load_full_host(void) {
    char *room = kit_room();
    size_t used = 0;
    for (size_t index = 0; index < FULL_CONFIGURED; index++) {
        int written = snprintf(room + used, KIT_ROOM - used, "S%02zu=fake-full-value-%02zu\nS%02zu_HOSTS=full.example\n",
                               index, index, index);
        if (written <= 0 || (size_t)written >= KIT_ROOM - used) {
            return SECRETS_E_ARG;
        }
        used += (size_t)written;
    }
    return kit_load_bytes(room, used);
}

static bool full_walk_holds(size_t position, const char *lead) {
    char value[VALUE_ROOM];
    size_t number = position < FULL_CONFIGURED ? position : position - FULL_CONFIGURED;
    int written = snprintf(value, sizeof value, "%s%02zu", lead, number);
    return written > 0 && kit_is(secrets_kit_walk("full.example", (uint16_t)position), value);
}

static void t_a_host_holds_at_most_32_secrets(ctest_t *test) {
    char value[VALUE_ROOM];
    CHECK_EQ_I64(test, load_full_host(), SECRETS_OK);
    for (size_t slot = 0; slot < SECRETS_TAKEN; slot++) {
        char name[VALUE_ROOM];
        (void)snprintf(name, sizeof name, "rule_%zu", slot);
        (void)snprintf(value, sizeof value, "fake-taken-%02zu", slot);
        CHECK_EQ_I64(test, secrets_kit_take(name, "full.example", value), SECRETS_OK);
    }
    CHECK_EQ_I64(test, secrets_kit_take("rule_9", "full.example", "fake-ninth"), SECRETS_E_FULL);
    for (size_t position = 0; position < FULL_HELD; position++) {
        CHECK(test, full_walk_holds(position, position < FULL_CONFIGURED ? "fake-full-value-" : "fake-taken-"));
    }
    CHECK_EQ_U64(test, FULL_HELD, 32);
    CHECK(test, kit_empty(secrets_kit_walk("full.example", FULL_HELD)));
}

CTEST_SUITE("secrets_walk_change", {"the_host_comparison_is_the_lookups", t_the_host_comparison_is_the_lookups},
            {"a_take_or_a_load_changes_the_list", t_a_take_or_a_load_changes_the_list},
            {"a_replaced_taken_value_is_walked_with_its_new_value", t_a_replaced_taken_value_is_walked_with_its_new_value},
            {"nothing_is_walked_after_a_forget_or_a_failed_load", t_nothing_is_walked_after_a_forget_or_a_failed_load},
            {"a_host_holds_at_most_32_secrets", t_a_host_holds_at_most_32_secrets})
