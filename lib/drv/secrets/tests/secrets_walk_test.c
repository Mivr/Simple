#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"

enum { WALK_MAX = 40, ROW_HOSTS = 3 };

static const char fixture[] = "ALPHA_KEY=fake-alpha-secret-1\n"
                              "ALPHA_KEY_HOSTS=api.example.com\n"
                              "BETA_TOKEN_HOSTS=pay.example.net,api.example.com\n"
                              "BETA_TOKEN=fake-beta-secret-2\n"
                              "ACCESS_LOCAL=fake-access-local-3\n"
                              "DELTA_ID=fake-delta-secret-4\n"
                              "DELTA_ID_HOSTS=delta.example\n"
                              "CONFIG_VALUE=fake-config-value-5\n"
                              "GAMMA_PIN=4711\n"
                              "GAMMA_PIN_HOSTS=api.example.com,delta.example\n";

typedef struct walk_row {
    const char *name;
    const char *value;
    const char *hosts[ROW_HOSTS];
} walk_row;

typedef struct walk_take {
    const char *name;
    const char *host;
    const char *value;
} walk_take;

static const walk_row rows[] = {
    {"ALPHA_KEY", "fake-alpha-secret-1", {"api.example.com", NULL, NULL}},
    {"BETA_TOKEN", "fake-beta-secret-2", {"pay.example.net", "api.example.com", NULL}},
    {"ACCESS_LOCAL", "fake-access-local-3", {NULL, NULL, NULL}},
    {"DELTA_ID", "fake-delta-secret-4", {"delta.example", NULL, NULL}},
    {"CONFIG_VALUE", "fake-config-value-5", {NULL, NULL, NULL}},
    {"GAMMA_PIN", "4711", {"api.example.com", "delta.example", NULL}},
};

static const walk_take takes[] = {
    {"access_token", "api.example.com", "fake-token-0001"},
    {"data.session_id", "Delta.Example", "fake-session-0002"},
    {"access_token", "pay.example.net", "fake-token-0003"},
    {"other", "nowhere.example", "fake-other-0004"},
};

static const char *const every_host[] = {"api.example.com", "pay.example.net", "delta.example",   "API.EXAMPLE.COM",
                                         "Delta.Example",   "nowhere.example", "api.example.com.", "example.com",
                                         "other.example",   "fake-alpha-secret-1", ""};

enum {
    ROW_COUNT = sizeof rows / sizeof rows[0],
    TAKE_COUNT = sizeof takes / sizeof takes[0],
    HOST_COUNT = sizeof every_host / sizeof every_host[0]
};

typedef struct walk_list {
    core_str_t views[WALK_MAX];
    size_t count;
    bool lookups_agree;
} walk_list;

static walk_list expected;

static core_str_t walk_view(core_str_t host, uint16_t position) {
    return secrets_for_host_at(kit_store(), host, position);
}

static bool same_view(core_str_t one, core_str_t two) {
    return one.ptr == two.ptr && one.len == two.len;
}

static unsigned char folded(char byte) {
    unsigned char value = (unsigned char)byte;
    return value >= 'A' && value <= 'Z' ? (unsigned char)(value + ('a' - 'A')) : value;
}

static bool folded_equal(core_str_t asked, const char *bound) {
    size_t length = strlen(bound);
    if (asked.len == 0 || asked.len != length) {
        return false;
    }
    for (size_t index = 0; index < length; index++) {
        if (folded(asked.ptr[index]) != folded(bound[index])) {
            return false;
        }
    }
    return true;
}

static bool row_binds(const walk_row *row, core_str_t host) {
    for (size_t index = 0; index < ROW_HOSTS && row->hosts[index] != NULL; index++) {
        if (folded_equal(host, row->hosts[index])) {
            return true;
        }
    }
    return false;
}

static void expect(core_str_t view, const char *value) {
    expected.lookups_agree = expected.lookups_agree && kit_is(view, value) && expected.count < WALK_MAX;
    if (expected.count < WALK_MAX) {
        expected.views[expected.count++] = view;
    }
}

static void build_expected(core_str_t host, size_t taken) {
    expected.count = 0;
    expected.lookups_agree = true;
    for (size_t row = 0; row < ROW_COUNT; row++) {
        if (row_binds(&rows[row], host)) {
            expect(secrets_for_host(kit_store(), kit_view(rows[row].name), host), rows[row].value);
        }
    }
    for (size_t take = 0; take < taken; take++) {
        if (folded_equal(host, takes[take].host)) {
            expect(secrets_taken(kit_store(), kit_view(takes[take].name), host), takes[take].value);
        }
    }
}

static bool walk_matches(core_str_t host, size_t taken) {
    bool matches;
    build_expected(host, taken);
    matches = expected.lookups_agree;
    for (size_t position = 0; position < expected.count; position++) {
        core_str_t got = walk_view(host, (uint16_t)position);
        matches = matches && same_view(got, expected.views[position]) && kit_inside_store(got);
    }
    return matches && kit_empty(walk_view(host, (uint16_t)expected.count));
}

static bool load_and_take(size_t taken) {
    bool loaded = kit_load(fixture) == SECRETS_OK;
    for (size_t take = 0; take < taken; take++) {
        loaded = loaded && secrets_kit_take(takes[take].name, takes[take].host, takes[take].value) == SECRETS_OK;
    }
    return loaded;
}

static void t_every_secret_for_a_host_is_listed_once_and_no_other(ctest_t *test) {
    static const char *const api[] = {"fake-alpha-secret-1", "fake-beta-secret-2", "4711", "fake-token-0001", NULL};
    static const char *const delta[] = {"fake-delta-secret-4", "4711", "fake-session-0002", NULL};
    static const char *const pay[] = {"fake-beta-secret-2", "fake-token-0003", NULL};
    static const char *const nowhere[] = {"fake-other-0004", NULL};
    static const char *const none[] = {NULL};
    CHECK(test, load_and_take(TAKE_COUNT));
    CHECK(test, kit_walk_is("api.example.com", api));
    CHECK(test, kit_walk_is("delta.example", delta));
    CHECK(test, kit_walk_is("pay.example.net", pay));
    CHECK(test, kit_walk_is("nowhere.example", nowhere));
    CHECK(test, kit_walk_is("other.example", none));
}

static void t_the_walk_equals_the_lookups_for_every_host_of_the_fixture(ctest_t *test) {
    for (size_t taken = 0; taken <= TAKE_COUNT; taken += TAKE_COUNT) {
        CHECK(test, load_and_take(taken));
        for (size_t host = 0; host < HOST_COUNT; host++) {
            CHECK(test, walk_matches(kit_view(every_host[host]), taken));
        }
    }
}

static bool never_walked(core_str_t local) {
    for (size_t host = 0; host < HOST_COUNT; host++) {
        for (uint16_t position = 0; position < WALK_MAX; position++) {
            core_str_t got = secrets_kit_walk(every_host[host], position);
            if (got.ptr == local.ptr || core_str_eq(got, local)) {
                return false;
            }
        }
    }
    return true;
}

static void t_a_secret_without_a_host_line_is_never_visited(ctest_t *test) {
    CHECK(test, load_and_take(TAKE_COUNT));
    CHECK(test, kit_is(kit_local("ACCESS_LOCAL"), "fake-access-local-3"));
    CHECK(test, never_walked(kit_local("ACCESS_LOCAL")));
    CHECK(test, never_walked(kit_local("CONFIG_VALUE")));
}

static void t_positions_past_the_end_are_empty(ctest_t *test) {
    CHECK(test, load_and_take(TAKE_COUNT));
    CHECK(test, kit_empty(secrets_kit_walk("api.example.com", 4)));
    CHECK(test, kit_empty(secrets_kit_walk("api.example.com", 5)));
    CHECK(test, kit_empty(secrets_kit_walk("api.example.com", 255)));
    CHECK(test, kit_empty(secrets_kit_walk("api.example.com", UINT16_MAX)));
    CHECK(test, kit_empty(secrets_kit_walk("other.example", 0)));
    CHECK(test, kit_empty(secrets_kit_walk("nowhere.example", 1)));
}

static void t_the_walked_views_lie_inside_the_store(ctest_t *test) {
    CHECK(test, load_and_take(TAKE_COUNT));
    for (size_t host = 0; host < HOST_COUNT; host++) {
        for (uint16_t position = 0; position < WALK_MAX; position++) {
            core_str_t got = secrets_kit_walk(every_host[host], position);
            CHECK(test, kit_empty(got) || kit_inside_store(got));
        }
    }
}

static void t_a_null_store_walks_nothing(ctest_t *test) {
    CHECK(test, load_and_take(TAKE_COUNT));
    CHECK(test, kit_empty(secrets_for_host_at(NULL, kit_view("api.example.com"), 0)));
    CHECK(test, kit_empty(secrets_for_host_at(NULL, kit_view(""), 0)));
}

CTEST_SUITE("secrets_walk",
            {"every_secret_for_a_host_is_listed_once_and_no_other", t_every_secret_for_a_host_is_listed_once_and_no_other},
            {"the_walk_equals_the_lookups_for_every_host_of_the_fixture",
             t_the_walk_equals_the_lookups_for_every_host_of_the_fixture},
            {"a_secret_without_a_host_line_is_never_visited", t_a_secret_without_a_host_line_is_never_visited},
            {"positions_past_the_end_are_empty", t_positions_past_the_end_are_empty},
            {"the_walked_views_lie_inside_the_store", t_the_walked_views_lie_inside_the_store},
            {"a_null_store_walks_nothing", t_a_null_store_walks_nothing})
