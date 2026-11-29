#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keywire/keywire.h"

enum { SCRATCH_ROOM = 16384, ASKED_ROOM = 8, OTHER_OP = 2, HTTP_TOO_MANY = 429, SESSION_BYTES = 2640 };

static const char team_issuer[] = "https://club-team.example.com";
static const char team_host[] = "club-team.example.com";

typedef struct {
    const char *issuer;
    core_str_t asked[ASKED_ROOM];
    size_t n_asked;
} fake_config_t;

static keywire_session_t g_session;
static char g_scratch_room[SCRATCH_ROOM];
static uint8_t g_done[CLUB_NET_DONE_ARG_BYTES];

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

static const void *no_slice(void *ctx, uint8_t slice) {
    (void)ctx;
    (void)slice;
    return NULL;
}

static club_net_wanted_t fetch_wanted(void) {
    club_net_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.call = 1;
    wanted.op = KEYWIRE_OP_FETCH;
    wanted.adapter = CLUB_ADAPTER_ACCESS;
    return wanted;
}

static bool build_with(fake_config_t *fake, const club_net_wanted_t *wanted, size_t scratch_cap,
                       club_request_t *request) {
    club_config_t config = {fake, fake_get};
    club_slices_t slices = {NULL, no_slice};
    core_buf_t scratch;
    if (!core_buf_init(&scratch, g_scratch_room, scratch_cap)) {
        return false;
    }
    return keywire_build(&g_session, &config, &slices, wanted, &scratch, request);
}

static void expect_text(ctest_t *t, core_str_t got, const char *want) {
    CHECK_EQ_MEM(t, got.ptr, got.len, want, strlen(want));
}

static void t_the_request_is_a_get_of_the_certs_path_on_the_issuer_host(ctest_t *t) {
    fake_config_t fake = {.issuer = team_issuer};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    memset(&request, 0xA5, sizeof request);
    CHECK(t, build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    expect_text(t, request.method, "GET");
    expect_text(t, request.host, team_host);
    expect_text(t, request.path, "/cdn-cgi/access/certs");
    CHECK_EQ_U64(t, request.content_type.len, 0);
    CHECK_EQ_U64(t, request.authorization.len, 0);
    CHECK_EQ_U64(t, request.body.len, 0);
}

static void t_the_host_is_copied_into_the_scratch(ctest_t *t) {
    fake_config_t fake = {.issuer = team_issuer};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    memset(g_scratch_room, 0x5A, sizeof g_scratch_room);
    CHECK(t, build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    CHECK(t, request.host.ptr == g_scratch_room);
    CHECK_EQ_MEM(t, g_scratch_room, strlen(team_host) + 1, team_host, strlen(team_host) + 1);
}

static void t_only_the_upper_case_issuer_key_is_asked(ctest_t *t) {
    fake_config_t fake = {.issuer = team_issuer};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    CHECK(t, build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    CHECK_EQ_U64(t, fake.n_asked, 1);
    expect_text(t, fake.asked[0], "ACCESS_ISSUER");
}

static void t_a_missing_issuer_builds_nothing(ctest_t *t) {
    fake_config_t fake = {.issuer = NULL};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    memset(&request, 0xA5, sizeof request);
    CHECK(t, !build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    CHECK_EQ_U64(t, request.method.len, 0xA5A5A5A5A5A5A5A5u);
}

static void t_an_issuer_that_is_not_https_and_a_host_builds_nothing(ctest_t *t) {
    static const char *const issuers[] = {"",
                                          "http://club-team.example.com",
                                          "https://club-team.example.com/",
                                          "https://club-team.example.com:443",
                                          "https://Club-team.example.com",
                                          "https://"};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    for (size_t at = 0; at < sizeof issuers / sizeof issuers[0]; at++) {
        fake_config_t fake = {.issuer = issuers[at]};
        CHECK(t, !build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    }
}

static void t_an_operation_other_than_fetch_builds_nothing(ctest_t *t) {
    fake_config_t fake = {.issuer = team_issuer};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    wanted.op = 0;
    CHECK(t, !build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    wanted.op = OTHER_OP;
    CHECK(t, !build_with(&fake, &wanted, SCRATCH_ROOM, &request));
    CHECK_EQ_U64(t, fake.n_asked, 0);
}

static void t_a_host_that_does_not_fit_the_scratch_builds_nothing(ctest_t *t) {
    fake_config_t fake = {.issuer = team_issuer};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    CHECK(t, !build_with(&fake, &wanted, 0, &request));
    CHECK(t, !build_with(&fake, &wanted, strlen(team_host), &request));
    CHECK(t, build_with(&fake, &wanted, strlen(team_host) + 1, &request));
    expect_text(t, request.host, team_host);
}

static void t_a_null_argument_builds_nothing(ctest_t *t) {
    fake_config_t fake = {.issuer = team_issuer};
    club_config_t config = {&fake, fake_get};
    club_config_t no_get = {&fake, NULL};
    club_slices_t slices = {NULL, no_slice};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    core_buf_t scratch;
    CHECK(t, core_buf_init(&scratch, g_scratch_room, SCRATCH_ROOM));
    CHECK(t, !keywire_build(NULL, &config, &slices, &wanted, &scratch, &request));
    CHECK(t, !keywire_build(&g_session, NULL, &slices, &wanted, &scratch, &request));
    CHECK(t, !keywire_build(&g_session, &no_get, &slices, &wanted, &scratch, &request));
    CHECK(t, !keywire_build(&g_session, &config, NULL, &wanted, &scratch, &request));
    CHECK(t, !keywire_build(&g_session, &config, &slices, NULL, &scratch, &request));
    CHECK(t, !keywire_build(&g_session, &config, &slices, &wanted, NULL, &request));
    CHECK(t, !keywire_build(&g_session, &config, &slices, &wanted, &scratch, NULL));
    CHECK(t, keywire_build(&g_session, &config, &slices, &wanted, &scratch, &request));
}

static void t_build_and_parse_fill_an_adapter_row(ctest_t *t) {
    fake_config_t fake = {.issuer = team_issuer};
    club_config_t config = {&fake, fake_get};
    club_slices_t slices = {NULL, no_slice};
    club_net_wanted_t wanted = fetch_wanted();
    club_request_t request;
    core_buf_t scratch;
    core_arena_t arena = {NULL, 0, 0};
    club_commands_t commands = {NULL, NULL};
    const club_adapter_t row = {"access", CLUB_ADAPTER_ACCESS, CLUB_SLICE_ACCESS, sizeof(keywire_session_t),
                                keywire_build, keywire_parse, NULL};
    CHECK_EQ_U64(t, row.session_bytes, SESSION_BYTES);
    CHECK(t, core_buf_init(&scratch, g_scratch_room, SCRATCH_ROOM));
    CHECK(t, row.build(&g_session, &config, &slices, &wanted, &scratch, &request));
    expect_text(t, request.host, team_host);
    CHECK_EQ_I64(t, row.parse(&g_session, &wanted, HTTP_TOO_MANY, view(""), &arena, &commands, g_done),
                 CLUB_NET_LIMITED);
}

CTEST_SUITE("keywire_build",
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
            {"build_and_parse_fill_an_adapter_row", t_build_and_parse_fill_an_adapter_row})
