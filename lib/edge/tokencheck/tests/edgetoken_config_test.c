#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tests/edgefx.h"

enum { AUDIENCE_ROOM = EDGETOKEN_AUDIENCE_MAX + 2 };

static char g_audience[AUDIENCE_ROOM];
static edgetoken_result_t g_out;

static bool config_ok_with(const char *issuer, core_str_t audience) {
    edgetoken_config_t config = {edgefx_view(issuer), audience};
    return edgetoken_config_ok(&config);
}

static bool audience_of(size_t len, char fill) {
    memset(g_audience, fill, sizeof g_audience);
    return config_ok_with(edgefx_issuer, (core_str_t){g_audience, len});
}

static void t_the_fixture_config_is_ok(ctest_t *test) {
    CHECK(test, edgetoken_config_ok(edgefx_config()));
    CHECK(test, !edgetoken_config_ok(NULL));
}

static void t_an_issuer_that_keyset_refuses_is_not_ok(ctest_t *test) {
    core_str_t audience = edgefx_view(edgefx_audience);
    CHECK(test, !config_ok_with("http://club-team.example.net", audience));
    CHECK(test, !config_ok_with("https://club-team.example.net/", audience));
    CHECK(test, !config_ok_with("https://club-team.example.net:443", audience));
    CHECK(test, !config_ok_with("https://Club-team.example.net", audience));
    CHECK(test, !config_ok_with("https://", audience));
    CHECK(test, !config_ok_with("", audience));
}

static void t_an_audience_of_1_to_128_printable_bytes_is_ok(ctest_t *test) {
    CHECK(test, audience_of(1, 'a'));
    CHECK(test, audience_of(EDGETOKEN_AUDIENCE_MAX, '~'));
    CHECK(test, audience_of(EDGETOKEN_AUDIENCE_MAX, '!'));
    CHECK(test, !audience_of(EDGETOKEN_AUDIENCE_MAX + 1, 'a'));
    CHECK(test, !audience_of(0, 'a'));
}

static void t_an_audience_with_a_space_control_or_high_byte_is_not_ok(ctest_t *test) {
    CHECK(test, !audience_of(4, ' '));
    CHECK(test, !audience_of(4, '\x7f'));
    CHECK(test, !audience_of(4, '\x80'));
    CHECK(test, !audience_of(4, '\0'));
    CHECK(test, !config_ok_with(edgefx_issuer, (core_str_t){NULL, 4}));
}

static void t_another_configured_issuer_refuses_todays_keys_and_tokens(ctest_t *test) {
    edgetoken_config_t config = {edgefx_view("https://club-team.example.org"), edgefx_view(edgefx_audience)};
    edgetoken_input_t input = {edgefx_token(EDGEFX_OK_2048), edgefx_keys(), &config, EDGEFX_NOW};
    CHECK_EQ_I64(test, edgetoken_run(&input, edgefx_scratch(), EDGETOKEN_SCRATCH_BYTES, &g_out), EDGETOKEN_E_NO_KEYS);
    memcpy(edgefx_keys()->issuer, "club-team.example.org", strlen("club-team.example.org"));
    CHECK_EQ_I64(test, edgetoken_run(&input, edgefx_scratch(), EDGETOKEN_SCRATCH_BYTES, &g_out), EDGETOKEN_E_ISSUER);
}

static void t_another_configured_audience_refuses_every_fixture_audience(ctest_t *test) {
    edgetoken_config_t config = {edgefx_view(edgefx_issuer), edgefx_view("0f1e2d3c4b5a69788796a5b4c3d2e1f1")};
    edgetoken_input_t input = {edgefx_token(EDGEFX_OK_AUD_LAST), edgefx_keys(), &config, EDGEFX_NOW};
    CHECK_EQ_I64(test, edgetoken_run(&input, edgefx_scratch(), EDGETOKEN_SCRATCH_BYTES, &g_out), EDGETOKEN_E_AUDIENCE);
    input.token = edgefx_token(EDGEFX_OK_SERVICE);
    CHECK_EQ_I64(test, edgetoken_run(&input, edgefx_scratch(), EDGETOKEN_SCRATCH_BYTES, &g_out), EDGETOKEN_E_AUDIENCE);
}

CTEST_SUITE("edgetoken_config", {"the_fixture_config_is_ok", t_the_fixture_config_is_ok},
            {"an_issuer_that_keyset_refuses_is_not_ok", t_an_issuer_that_keyset_refuses_is_not_ok},
            {"an_audience_of_1_to_128_printable_bytes_is_ok", t_an_audience_of_1_to_128_printable_bytes_is_ok},
            {"an_audience_with_a_space_control_or_high_byte_is_not_ok",
             t_an_audience_with_a_space_control_or_high_byte_is_not_ok},
            {"another_configured_issuer_refuses_todays_keys_and_tokens",
             t_another_configured_issuer_refuses_todays_keys_and_tokens},
            {"another_configured_audience_refuses_every_fixture_audience",
             t_another_configured_audience_refuses_every_fixture_audience})
