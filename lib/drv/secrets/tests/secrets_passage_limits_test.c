#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"

enum { LINES = 12, TAKERS = 8, OTHER_KEYS = SECRETS_KEYS - LINES, ANSWER_ROOM = 32, ORDER_NAMES = 4, ORDER_HOSTS = 8 };

typedef struct order_answer {
    char bytes[ANSWER_ROOM];
    size_t len;
    bool held;
} order_answer;

static const char *const merged_files[] = {
    "ALPHA_KEY=fake-alpha-secret-1\nALPHA_KEY_HOSTS=api.example.com\nBETA_TOKEN_HOSTS=pay.example.net,api.example.com\n"
    "BETA_TOKEN=fake-beta-secret-2\nACCESS_LOCAL=fake-access-local-3\nDELTA_ID=fake-delta-secret-4\n"
    "DELTA_ID_HOSTS=delta.example\nCONFIG_VALUE=fake-config-value-5\nGAMMA_PIN=4711\nGAMMA_PIN_HOSTS=api.example.com,delta.example\n",
    "BETA_TOKEN_HOSTS=pay.example.net,api.example.com,b-2.example.org,9.example\nBETA_TOKEN=fake-beta-secret-2\n",
    "SESSION=fake-loaded-session\nSESSION_HOSTS=pos.example.com\nPLAIN=fake-plain-local\n",
    "DELTA_KEY=fake-wipe-delta-33\nDELTA_KEY_HOSTS=api.example.com\n",
    "X_TAKEN=fake-x-taken-secret\nX_TAKEN_HOSTS=api.example.com,delta.example\n",
    "",
};

static const char *const merged_hosts[] = {"api.example.com", "pay.example.net", "delta.example", "pos.example.com",
                                           "Delta.Example",   "b-2.example.org", "9.example",     "nowhere.example"};

static const char *const merged_names[] = {"access_token", "data.session_id", "ALPHA_KEY", "X_TAKEN", "other"};

static char hosts_room[LINES][SECRETS_HOSTS][CREDFILE_HOST_MAX + 1];
static char name_room[SECRETS_NAME_MAX + 1];
static char value_room[TAKERS][SECRETS_VALUE_MAX + 1];
static order_answer answers[ORDER_NAMES][ORDER_HOSTS];
static size_t walk_counts[ORDER_HOSTS];

static bool own_slot(const char *host, size_t slot) {
    const secrets_slot *held = &kit_store()->slots[slot];
    core_str_t name = {held->name, held->name_len};
    return held->used == 1 && secrets_taken(kit_store(), name, kit_view(host)).ptr == held->value;
}

static bool walked_slot(core_str_t view, size_t *slot) {
    while (*slot < SECRETS_TAKEN && view.ptr != kit_store()->slots[*slot].value) {
        (*slot)++;
    }
    return *slot < SECRETS_TAKEN;
}

static bool walk_as_before(const char *host) {
    uint16_t position = 0;
    size_t slot = 0;
    size_t own = 0;
    while (secrets_kit_walk(host, position).ptr != NULL && secrets_kit_walk(host, position).ptr < kit_store()->bytes + CREDFILE_BYTES) {
        position++;
    }
    for (core_str_t view = secrets_kit_walk(host, position); view.ptr != NULL; view = secrets_kit_walk(host, ++position)) {
        if (!walked_slot(view, &slot) || !own_slot(host, slot)) {
            return false;
        }
        slot++;
        own++;
    }
    for (size_t index = 0; index < SECRETS_TAKEN; index++) {
        own -= own_slot(host, index) ? 1u : 0u;
    }
    return own == 0;
}

static bool lookups_as_before(void) {
    for (size_t host = 0; host < sizeof merged_hosts / sizeof merged_hosts[0]; host++) {
        for (size_t name = 0; name < sizeof merged_names / sizeof merged_names[0]; name++) {
            core_str_t exact = kit_taken(merged_names[name], merged_hosts[host]);
            if (kit_taken_for(merged_names[name], merged_hosts[host]).ptr != exact.ptr) {
                return false;
            }
        }
        if (!walk_as_before(merged_hosts[host])) {
            return false;
        }
    }
    return true;
}

static void t_a_file_without_passages_behaves_as_before(ctest_t *test) {
    for (size_t file = 0; file < sizeof merged_files / sizeof merged_files[0]; file++) {
        CHECK_EQ_I64(test, kit_load(merged_files[file]), SECRETS_OK);
        CHECK(test, lookups_as_before());
        for (size_t index = 0; index < TAKERS; index++) {
            const char *host = merged_hosts[index % 4u];
            CHECK_EQ_I64(test, secrets_kit_take(merged_names[index % 5u], host, index % 2u ? "fake-odd-value-01" : "fake-even-2"),
                         SECRETS_OK);
        }
        CHECK(test, lookups_as_before());
        CHECK_EQ_I64(test, secrets_kit_take("access_token", "API.Example.Com", "fake-replaced-03"), SECRETS_OK);
        CHECK(test, lookups_as_before());
    }
}

static void t_a_passage_names_its_taking_host_exactly(ctest_t *test) {
    static const char *const near[] = {"login.example.", "x.login.example", "login.exampl", "login.example:443", "ogin.example"};
    CHECK_EQ_I64(test, kit_load("VENDOR_TAKEN_HOSTS=login.example,api.example\n"), SECRETS_OK);
    for (size_t index = 0; index < sizeof near / sizeof near[0]; index++) {
        CHECK_EQ_I64(test, secrets_kit_take("access_token", near[index], "fake-near-value-1"), SECRETS_OK);
    }
    CHECK(test, kit_empty(kit_taken_for("access_token", "api.example")));
    CHECK(test, kit_empty(secrets_kit_walk("api.example", 0)));
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "LOGIN.Example", "fake-upper-value-2"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken_for("access_token", "api.example"), "fake-upper-value-2"));
    CHECK(test, kit_is(kit_taken_for("access_token", "Api.EXAMPLE"), "fake-upper-value-2"));
    CHECK(test, kit_is(secrets_kit_walk("api.example", 0), "fake-upper-value-2") && kit_empty(secrets_kit_walk("api.example", 1)));
}

static void t_a_passage_to_the_taking_host_itself_changes_nothing(ctest_t *test) {
    static const char *const once[] = {"fake-self-value-1", NULL};
    static const char *const none[] = {NULL};
    CHECK_EQ_I64(test, kit_load("SELF_TAKEN_HOSTS=login.example\n"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "login.example", "fake-self-value-1"), SECRETS_OK);
    CHECK(test, kit_is(kit_taken_for("access_token", "login.example"), "fake-self-value-1"));
    CHECK(test, kit_is(kit_taken_for("access_token", "LOGIN.example"), "fake-self-value-1"));
    CHECK(test, kit_empty(kit_taken_for("access_token", "api.example")));
    CHECK(test, kit_walk_is("login.example", once) && kit_walk_is("api.example", none));
    CHECK_EQ_I64(test, kit_load("SELF_TAKEN_HOSTS=login.example,login.example\n"), SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 1: SELF_TAKEN_HOSTS names a host twice"));
    CHECK_EQ_I64(test, kit_load("SELF_TAKEN_HOSTS=login.example,api.example\n"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "login.example", "fake-self-value-1"), SECRETS_OK);
    CHECK(test, kit_walk_is("login.example", once) && kit_walk_is("api.example", once));
}

static void put_long_host(core_buf_t *file, size_t line, size_t position) {
    char *host = hosts_room[line][position];
    memset(host, 'x', CREDFILE_HOST_MAX);
    host[0] = 'h';
    host[1] = (char)('a' + line);
    host[2] = (char)('a' + position);
    host[CREDFILE_HOST_MAX] = '\0';
    core_buf_put_str(file, kit_view(host));
}

static size_t limit_file(size_t keys) {
    core_buf_t file;
    if (!core_buf_init(&file, kit_room(), KIT_ROOM)) {
        return 0;
    }
    for (size_t line = 0; line < LINES; line++) {
        core_buf_put_char(&file, 'P');
        core_buf_put_char(&file, (char)('A' + line));
        core_buf_put_str(&file, kit_view("_TAKEN_HOSTS="));
        for (size_t position = 0; position < SECRETS_HOSTS; position++) {
            core_buf_put_str(&file, kit_view(position == 0 ? "" : ","));
            put_long_host(&file, line, position);
        }
        core_buf_put_char(&file, '\n');
    }
    for (size_t key = LINES; key < keys; key++) {
        core_buf_put_char(&file, 'K');
        core_buf_put_u64(&file, key);
        core_buf_put_str(&file, kit_view("=fake-limit\n"));
    }
    return core_buf_overflow(&file) ? 0 : core_buf_len(&file);
}

static void fill_takers(void) {
    memset(name_room, 'n', SECRETS_NAME_MAX);
    name_room[SECRETS_NAME_MAX] = '\0';
    for (size_t taker = 0; taker < TAKERS; taker++) {
        size_t len = taker == 0 ? SECRETS_VALUE_MAX : 16u + taker;
        memset(value_room[taker], (char)('A' + taker), len);
        value_room[taker][len] = '\0';
    }
}

static bool taker_reaches(size_t taker) {
    for (size_t position = 0; position < SECRETS_HOSTS; position++) {
        const char *host = hosts_room[taker][position];
        if (!kit_is(kit_taken_for(name_room, host), value_room[taker]) || !kit_is(secrets_kit_walk(host, 0), value_room[taker])) {
            return false;
        }
        if (!kit_empty(secrets_kit_walk(host, 1))) {
            return false;
        }
    }
    return true;
}

static bool every_taker_kept(void) {
    for (size_t taker = 0; taker < TAKERS; taker++) {
        if (secrets_kit_take(name_room, hosts_room[taker][0], value_room[taker]) != SECRETS_OK) {
            return false;
        }
    }
    return secrets_kit_take(name_room, hosts_room[TAKERS][0], "fake-ninth-value") == SECRETS_E_FULL;
}

static bool every_taker_reaches_its_hosts(void) {
    for (size_t taker = 0; taker < TAKERS; taker++) {
        if (!taker_reaches(taker)) {
            return false;
        }
    }
    for (size_t line = TAKERS; line < LINES; line++) {
        if (!kit_empty(kit_taken_for(name_room, hosts_room[line][1])) || !kit_empty(secrets_kit_walk(hosts_room[line][3], 0))) {
            return false;
        }
    }
    return true;
}

static void t_eight_taken_values_and_passages_at_their_limits(ctest_t *test) {
    size_t len = limit_file(SECRETS_KEYS + 1u);
    fill_takers();
    CHECK(test, len > 0 && len <= CREDFILE_BYTES);
    CHECK_EQ_I64(test, kit_load_bytes(kit_room(), len), SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 49: it has more than 48 keys"));
    len = limit_file(SECRETS_KEYS);
    CHECK_EQ_I64(test, kit_load_bytes(kit_room(), len), SECRETS_OK);
    CHECK(test, every_taker_kept());
    CHECK(test, every_taker_reaches_its_hosts());
    hosts_room[2][3][0] = 'H';
    CHECK(test, kit_is(kit_taken_for(name_room, hosts_room[2][3]), value_room[2]));
}

static const char order_file[] = "A_TAKEN_HOSTS=one.example,two.example,four.example\nB_TAKEN_HOSTS=two.example,three.example\n"
                                 "C=fake-configured-c\nC_HOSTS=two.example\n";

static const char *const order_takes[TAKERS][3] = {
    {"tok", "one.example", "fake-order-v1"},   {"tok", "two.example", "fake-order-v2"},
    {"ses", "one.example", "fake-order-v3"},   {"ses", "three.example", "fake-order-v4"},
    {"tok", "four.example", "fake-order-v5"},  {"id", "two.example", "fake-order-v6"},
    {"id", "ONE.example", "fake-order-v7"},    {"C", "Three.Example", "fake-order-v8"},
};

static const char *const order_names[ORDER_NAMES] = {"tok", "ses", "id", "C"};
static const char *const order_hosts[ORDER_HOSTS] = {"one.example", "two.example", "three.example", "four.example",
                                                     "five.example", "ONE.EXAMPLE", "Two.example", "example"};

static bool taken_in_order(bool reversed) {
    if (kit_load(order_file) != SECRETS_OK) {
        return false;
    }
    for (size_t step = 0; step < TAKERS; step++) {
        const char *const *take = order_takes[reversed ? TAKERS - 1u - step : step];
        if (secrets_kit_take(take[0], take[1], take[2]) != SECRETS_OK) {
            return false;
        }
    }
    return true;
}

static void record_answers(void) {
    for (size_t name = 0; name < ORDER_NAMES; name++) {
        for (size_t host = 0; host < ORDER_HOSTS; host++) {
            core_str_t got = kit_taken_for(order_names[name], order_hosts[host]);
            order_answer *answer = &answers[name][host];
            answer->held = got.ptr != NULL;
            answer->len = got.len < ANSWER_ROOM ? got.len : ANSWER_ROOM;
            memcpy(answer->bytes, got.ptr == NULL ? "" : got.ptr, got.ptr == NULL ? 0 : answer->len);
        }
    }
}

static bool among_answers(size_t host, core_str_t view) {
    for (size_t name = 0; name < ORDER_NAMES; name++) {
        const order_answer *answer = &answers[name][host];
        if (answer->held && core_str_eq((core_str_t){answer->bytes, answer->len}, view)) {
            return true;
        }
    }
    return core_str_eq(view, kit_view("fake-configured-c"));
}

static bool same_answers(void) {
    for (size_t name = 0; name < ORDER_NAMES; name++) {
        for (size_t host = 0; host < ORDER_HOSTS; host++) {
            core_str_t got = kit_taken_for(order_names[name], order_hosts[host]);
            const order_answer *answer = &answers[name][host];
            if ((got.ptr != NULL) != answer->held || !core_str_eq(got, (core_str_t){answer->bytes, answer->len})) {
                return false;
            }
        }
    }
    return true;
}

static bool same_walks(bool first) {
    for (size_t host = 0; host < ORDER_HOSTS; host++) {
        size_t count = 0;
        for (core_str_t view = secrets_kit_walk(order_hosts[host], 0); view.ptr != NULL; view = secrets_kit_walk(order_hosts[host], (uint16_t)count)) {
            if (!among_answers(host, view)) {
                return false;
            }
            count++;
        }
        if (!first && walk_counts[host] != count) {
            return false;
        }
        walk_counts[host] = count;
    }
    return true;
}

static bool answer_is(size_t name, size_t host, const char *want) {
    const order_answer *answer = &answers[name][host];
    if (want == NULL) {
        return !answer->held;
    }
    return answer->held && core_str_eq((core_str_t){answer->bytes, answer->len}, kit_view(want));
}

typedef struct order_expected {
    size_t name;
    size_t host;
    const char *want;
} order_expected;

static bool expected_answers(void) {
    static const order_expected rows[] = {
        {0, 1, "fake-order-v2"}, {0, 2, "fake-order-v2"}, {0, 4, NULL}, {1, 1, "fake-order-v3"}, {1, 2, "fake-order-v4"},
        {1, 4, NULL},            {2, 1, "fake-order-v6"}, {2, 3, "fake-order-v7"}, {3, 2, "fake-order-v8"}, {3, 1, NULL},
    };
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        if (!answer_is(rows[row].name, rows[row].host, rows[row].want)) {
            return false;
        }
    }
    return walk_counts[1] == 4;
}

static void t_the_lookup_does_not_depend_on_the_order_of_takes(ctest_t *test) {
    CHECK(test, taken_in_order(false));
    record_answers();
    CHECK(test, same_walks(true));
    CHECK(test, expected_answers());
    CHECK(test, taken_in_order(true));
    CHECK(test, same_answers());
    CHECK(test, same_walks(false));
    CHECK(test, kit_empty(kit_for_host("C", "three.example")));
    CHECK(test, kit_is(kit_for_host("C", "two.example"), "fake-configured-c"));
}

CTEST_SUITE("secrets_passage_limits",
            {"a_file_without_passages_behaves_as_before", t_a_file_without_passages_behaves_as_before},
            {"a_passage_names_its_taking_host_exactly", t_a_passage_names_its_taking_host_exactly},
            {"a_passage_to_the_taking_host_itself_changes_nothing", t_a_passage_to_the_taking_host_itself_changes_nothing},
            {"eight_taken_values_and_passages_at_their_limits", t_eight_taken_values_and_passages_at_their_limits},
            {"the_lookup_does_not_depend_on_the_order_of_takes", t_the_lookup_does_not_depend_on_the_order_of_takes})
