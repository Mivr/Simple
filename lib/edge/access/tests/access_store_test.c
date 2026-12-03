#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

enum { ENFORCE = EDGEKIT_MODE_ENFORCE, LOG = EDGEKIT_MODE_LOG, OTHER_BIT = 0x80 };

static edgekit_outcome g_outcome;

static bool build(const char *form, edgekit_token token, uint8_t mode) {
    edgekit_case item = edgekit_named(form, token, EDGEKIT_NORMAL, mode);
    return edgekit_build_case(&item);
}

static const endpoints_rows *no_rows(void *context) {
    (void)context;
    return NULL;
}

static bool endpoint_refused(void) {
    return edgekit_run(&g_outcome) == EDGE_REFUSED && g_outcome.refused.reason == HTTP_REFUSED_ENDPOINT;
}

static void t_damaged_endpoint_rows_serve_nothing(ctest_t *test) {
    CHECK(test, build("post_mcp", EDGEKIT_NONE, ENFORCE));
    edgekit_rows()->endpoint_count = ENDPOINTS_ROWS_MAX + 1;
    CHECK(test, endpoint_refused());
    CHECK(test, build("post_mcp", EDGEKIT_NONE, ENFORCE));
    edgekit_rows()->endpoints[0].path_bytes = ENDPOINTS_PATH_MAX + 1;
    CHECK(test, endpoint_refused());
    CHECK(test, build("post_mcp", EDGEKIT_NONE, ENFORCE));
    edgekit_rows()->endpoints[0].accepted = 0;
    CHECK(test, endpoint_refused());
}

static void t_a_row_without_a_reader_or_verb_serves_nothing(ctest_t *test) {
    CHECK(test, build("brew_mcp", EDGEKIT_NONE, ENFORCE));
    edgekit_rows()->endpoints[0].verbs = UINT8_MAX;
    CHECK(test, endpoint_refused());
    CHECK_EQ_U64(test, g_outcome.refused.verb, HTTPROUTE_OTHER);
    CHECK(test, build("post_mcp", EDGEKIT_NONE, ENFORCE));
    edgekit_config()->endpoints = no_rows;
    CHECK(test, endpoint_refused());
    CHECK(test, build("post_mcp", EDGEKIT_NONE, ENFORCE));
    edgekit_config()->endpoints = NULL;
    CHECK(test, endpoint_refused());
}

static void t_a_second_row_serves_its_own_path_and_methods(ctest_t *test) {
    endpoints_endpoint *row = &edgekit_rows()->endpoints[1];
    CHECK(test, build("get_other", EDGEKIT_NONE, ENFORCE));
    memcpy(row->path, "/other", 6);
    row->path_bytes = 6;
    row->verbs = 1u << (HTTPROUTE_GET - 1) | OTHER_BIT;
    row->serve = ENDPOINTS_SERVE_MCP;
    row->accepted = 1;
    edgekit_rows()->endpoint_count = 2;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_RECEIVED);
    CHECK(test, core_str_eq(g_outcome.path, core_str_from_cstr("/other")));
    CHECK_EQ_U64(test, g_outcome.received.verb, HTTPROUTE_GET);
}

static uint8_t verdict_with(void (*damage)(signin_store *keys)) {
    if (!build("post_mcp", EDGEKIT_PERSON, LOG)) {
        return UINT8_MAX;
    }
    damage(edgekit_keys());
    (void)edgekit_run(&g_outcome);
    return g_outcome.check.verdict;
}

static void issuer_too_long(signin_store *keys) {
    keys->issuer_bytes = SIGNIN_HOST_MAX + 1;
}

static void issuer_upper(signin_store *keys) {
    keys->issuer[0] = 'C';
}

static void too_many_keys(signin_store *keys) {
    keys->store.n_keys = UINT32_MAX;
}

static void kid_too_long(signin_store *keys) {
    keys->store.key[0].kid_len = UINT8_MAX;
}

static void modulus_too_long(signin_store *keys) {
    keys->store.key[0].key.n_len = UINT16_MAX;
}

static void fetched_in_the_future(signin_store *keys) {
    keys->store.fetched_utc = INT64_MAX;
    keys->age_s = 0;
}

static void fetched_never(signin_store *keys) {
    keys->store.fetched_utc = INT64_MIN;
    keys->age_known = 0;
}

static void t_damaged_key_records_check_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, verdict_with(issuer_too_long), 5);
    CHECK_EQ_U64(test, verdict_with(issuer_upper), 5);
    CHECK_EQ_U64(test, verdict_with(too_many_keys), 5);
    CHECK_EQ_U64(test, verdict_with(kid_too_long), 7);
    CHECK_EQ_U64(test, verdict_with(modulus_too_long), 7);
    CHECK_EQ_U64(test, verdict_with(fetched_never), 5);
    CHECK_EQ_U64(test, verdict_with(fetched_in_the_future), 0);
    CHECK_EQ_U64(test, g_outcome.check.identity, 1);
}

static void t_an_origin_list_past_its_cap_refuses_every_origin(ctest_t *test) {
    CHECK(test, build("post_mcp", EDGEKIT_NONE, ENFORCE));
    edgekit_config()->origin_count = EDGE_ORIGINS + 1;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.reason, HTTP_REFUSED_ORIGIN);
    CHECK(test, build("post_mcp", EDGEKIT_NONE, ENFORCE));
    edgekit_config()->origin_count = 0;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_RECEIVED);
    CHECK(test, build("origin_allowed", EDGEKIT_NONE, ENFORCE));
    edgekit_config()->origins[0] = (core_str_t){NULL, 5};
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.reason, HTTP_REFUSED_ORIGIN);
}

static void t_a_mode_other_than_log_is_enforce(ctest_t *test) {
    static const uint8_t modes[] = {0, 3, UINT8_MAX};
    for (size_t index = 0; index < sizeof modes; index++) {
        CHECK(test, build("post_mcp", EDGEKIT_PERSON_BAD, modes[index]));
        CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
        CHECK_EQ_U64(test, g_outcome.refused.reason, HTTP_REFUSED_FORGED);
        CHECK_EQ_U64(test, g_outcome.check.mode, ENFORCE);
    }
}

static void t_a_bad_configuration_cannot_check(ctest_t *test) {
    CHECK(test, build("post_mcp", EDGEKIT_PERSON, ENFORCE));
    edgekit_config()->issuer = (core_str_t){"http://club-team.example.net", 28};
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_RECEIVED);
    CHECK_EQ_U64(test, g_outcome.check.verdict, 1);
    CHECK(test, build("post_mcp", EDGEKIT_PERSON, ENFORCE));
    edgekit_config()->audience = (core_str_t){NULL, 0};
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_RECEIVED);
    CHECK_EQ_U64(test, g_outcome.check.verdict, 1);
    CHECK(test, build("post_mcp", EDGEKIT_PERSON, ENFORCE));
    edgekit_frame()->now_utc = 0;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_RECEIVED);
    CHECK_EQ_U64(test, g_outcome.check.verdict, 2);
    CHECK_EQ_U64(test, g_outcome.admission.kind, CALLER_ADMIT_REFUSED);
}

CTEST_SUITE("access_store", {"damaged_endpoint_rows_serve_nothing", t_damaged_endpoint_rows_serve_nothing},
            {"a_row_without_a_reader_or_verb_serves_nothing", t_a_row_without_a_reader_or_verb_serves_nothing},
            {"a_second_row_serves_its_own_path_and_methods", t_a_second_row_serves_its_own_path_and_methods},
            {"damaged_key_records_check_nothing", t_damaged_key_records_check_nothing},
            {"an_origin_list_past_its_cap_refuses_every_origin", t_an_origin_list_past_its_cap_refuses_every_origin},
            {"a_mode_other_than_log_is_enforce", t_a_mode_other_than_log_is_enforce},
            {"a_bad_configuration_cannot_check", t_a_bad_configuration_cannot_check})
