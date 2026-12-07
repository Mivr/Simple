#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"

enum { SCRATCH_ROOM = 16384, ASKED_ROOM = 8, OTHER_OP = 2, HTTP_TOO_MANY = 429, SESSION_BYTES = 2640 };

static const char team_issuer[] = "https://club-team.example.com";
static const char team_host[] = "club-team.example.com";

typedef struct fake_config_t {
    const char *issuer;
    core_str_t asked[ASKED_ROOM];
    size_t n_asked;
} fake_config_t;

static keyset_session_t g_session;
static char g_scratch_room[SCRATCH_ROOM];
static uint8_t g_done[KEYSET_DONE_ARG_BYTES];

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static core_str_t fake_get(void *ctx, core_str_t key) {
    fake_config_t *fake = ctx;
    if (fake->n_asked < ASKED_ROOM) {
        fake->asked[fake->n_asked++] = key;
    }
    if (fake->issuer == NULL || !core_str_eq(key, view("ACCESS_ISSUER"))) {
        return (core_str_t){NULL, 0};
    }
    return view(fake->issuer);
}

static keyset_wanted_t fetch_wanted(void) {
    keyset_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.operation = KEYSET_OP_FETCH;
    return wanted;
}

static bool build_with(fake_config_t *fake, const keyset_wanted_t *wanted, size_t scratch_cap,
                       keyset_request_t *request) {
    keyset_config_t config = {fake, fake_get};
    core_buf_t scratch;
    if (!core_buf_init(&scratch, g_scratch_room, scratch_cap)) {
        return false;
    }
    return keyset_build(&config, wanted, &scratch, request);
}

static void expect_text(ctest_t *test, core_str_t got, const char *want) {
    CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static void t_the_request_is_a_get_of_the_certs_path_on_the_issuer_host(ctest_t *test) {
    fake_config_t fake = {.issuer = team_issuer};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    memset(&request, 0xA5, sizeof request);
    CHECK(test, build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    expect_text(test, request.method, "GET");
    expect_text(test, request.host, team_host);
    expect_text(test, request.path, "/cdn-cgi/access/certs");
    CHECK_EQ_U64(test, request.content_type.len, 0);
    CHECK_EQ_U64(test, request.authorization.len, 0);
    CHECK_EQ_U64(test, request.body.len, 0);
}

static void t_the_host_is_copied_into_the_scratch(ctest_t *test) {
    fake_config_t fake = {.issuer = team_issuer};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    memset(g_scratch_room, 0x5A, sizeof g_scratch_room);
    CHECK(test, build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    CHECK(test, request.host.ptr == g_scratch_room);
    CHECK_EQ_MEM(test, g_scratch_room, strlen(team_host) + 1, team_host, strlen(team_host) + 1);
}

static void t_only_the_upper_case_issuer_key_is_asked(ctest_t *test) {
    fake_config_t fake = {.issuer = team_issuer};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    CHECK(test, build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    CHECK_EQ_U64(test, fake.n_asked, 1);
    expect_text(test, fake.asked[0], "ACCESS_ISSUER");
}

static void t_a_missing_issuer_builds_nothing(ctest_t *test) {
    fake_config_t fake = {.issuer = NULL};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    memset(&request, 0xA5, sizeof request);
    CHECK(test, !build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    CHECK_EQ_U64(test, request.method.len, 0xA5A5A5A5A5A5A5A5u);
}

static void t_an_issuer_that_is_not_https_and_a_host_builds_nothing(ctest_t *test) {
    static const char *const issuers[] = {"",
                                          "http://club-team.example.com",
                                          "https://club-team.example.com/",
                                          "https://club-team.example.com:443",
                                          "https://Club-team.example.com",
                                          "https://"};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    for (size_t index = 0; index < sizeof issuers / sizeof issuers[0]; index++) {
        fake_config_t fake = {.issuer = issuers[index]};
        CHECK(test, !build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    }
}

static void t_an_operation_other_than_fetch_builds_nothing(ctest_t *test) {
    fake_config_t fake = {.issuer = team_issuer};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    wanted.operation = 0;
    CHECK(test, !build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    wanted.operation = OTHER_OP;
    CHECK(test, !build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    CHECK_EQ_U64(test, fake.n_asked, 0);
}

static void t_a_host_that_does_not_fit_the_scratch_builds_nothing(ctest_t *test) {
    fake_config_t fake = {.issuer = team_issuer};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    CHECK(test, !build_with(&fake, &wanted, 0, &request));
    CHECK(test, !build_with(&fake, &wanted, strlen(team_host), &request));
    CHECK(test, build_with(&fake, &wanted, strlen(team_host) + 1, &request));
    expect_text(test, request.host, team_host);
}

static void t_a_null_argument_builds_nothing(ctest_t *test) {
    fake_config_t fake = {.issuer = team_issuer};
    keyset_config_t config = {&fake, fake_get};
    keyset_config_t no_get = {&fake, NULL};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    core_buf_t scratch;
    CHECK(test, core_buf_init(&scratch, g_scratch_room, SCRATCH_ROOM));
    CHECK(test, !keyset_build(NULL, &wanted, &scratch, &request));
    CHECK(test, !keyset_build(&no_get, &wanted, &scratch, &request));
    CHECK(test, !keyset_build(&config, NULL, &scratch, &request));
    CHECK(test, !keyset_build(&config, &wanted, NULL, &request));
    CHECK(test, !keyset_build(&config, &wanted, &scratch, NULL));
    CHECK(test, keyset_build(&config, &wanted, &scratch, &request));
}

static void t_build_and_parse_serve_one_fetch(ctest_t *test) {
    fake_config_t fake = {.issuer = team_issuer};
    keyset_wanted_t wanted = fetch_wanted();
    keyset_request_t request;
    keyset_answer_t answer = {&wanted, view(""), HTTP_TOO_MANY};
    core_arena_t arena = {NULL, 0, 0};
    CHECK_EQ_U64(test, sizeof(keyset_session_t), SESSION_BYTES);
    CHECK(test, build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    expect_text(test, request.host, team_host);
    CHECK_EQ_I64(test, keyset_parse(&g_session, &answer, &arena, g_done), KEYSET_NET_LIMITED);
}

CTEST_SUITE("keyset_build",
            {"the_request_is_a_get_of_the_certs_path_on_the_issuer_host",
             t_the_request_is_a_get_of_the_certs_path_on_the_issuer_host},
            {"the_host_is_copied_into_the_scratch", t_the_host_is_copied_into_the_scratch},
            {"only_the_upper_case_issuer_key_is_asked", t_only_the_upper_case_issuer_key_is_asked},
            {"a_missing_issuer_builds_nothing", t_a_missing_issuer_builds_nothing},
            {"an_issuer_that_is_not_https_and_a_host_builds_nothing",
             t_an_issuer_that_is_not_https_and_a_host_builds_nothing},
            {"an_operation_other_than_fetch_builds_nothing", t_an_operation_other_than_fetch_builds_nothing},
            {"a_host_that_does_not_fit_the_scratch_builds_nothing",
             t_a_host_that_does_not_fit_the_scratch_builds_nothing},
            {"a_null_argument_builds_nothing", t_a_null_argument_builds_nothing},
            {"build_and_parse_serve_one_fetch", t_build_and_parse_serve_one_fetch})
