#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

enum { VERDICT_COUNT = TOKENCHECK_E_EMAIL + 1, AUDIENCE_ROOM = TOKENCHECK_AUDIENCE_MAX + 2 };

static const char *const expected_words[VERDICT_COUNT] = {
    "ok",        "arg",      "clock",  "shape",    "alg",   "no_keys", "kid_bad",  "kid_unknown",
    "signature", "internal", "issuer", "audience", "times", "not_yet", "expired", "email",
};

static const tokencheck_class_t expected_classes[VERDICT_COUNT] = {
    TOKENCHECK_PASS,        TOKENCHECK_UNCHECKABLE, TOKENCHECK_UNCHECKABLE, TOKENCHECK_FORGED,
    TOKENCHECK_FORGED,      TOKENCHECK_UNCHECKABLE, TOKENCHECK_FORGED,      TOKENCHECK_UNCHECKABLE,
    TOKENCHECK_FORGED,      TOKENCHECK_UNCHECKABLE, TOKENCHECK_FORGED,      TOKENCHECK_FORGED,
    TOKENCHECK_FORGED,      TOKENCHECK_STALE,       TOKENCHECK_STALE,       TOKENCHECK_NO_EMAIL,
};

static char g_audience[AUDIENCE_ROOM];

static bool config_ok_with(const char *issuer, core_str_t audience) {
    tokencheck_config_t config = {tkfx_view(issuer), audience};
    return tokencheck_config_ok(&config);
}

static bool audience_of(size_t len, char fill) {
    memset(g_audience, fill, sizeof g_audience);
    return config_ok_with(tkfx_issuer, (core_str_t){g_audience, len});
}

static void t_every_verdict_has_its_word(ctest_t *t) {
    for (int verdict = 0; verdict < VERDICT_COUNT; verdict++) {
        CHECK_EQ_STR(t, tokencheck_word((tokencheck_verdict_t)verdict), expected_words[verdict]);
    }
}

static void t_a_value_past_the_last_verdict_is_unknown(ctest_t *t) {
    CHECK_EQ_STR(t, tokencheck_word((tokencheck_verdict_t)VERDICT_COUNT), "unknown");
    CHECK_EQ_STR(t, tokencheck_word((tokencheck_verdict_t)1000), "unknown");
}

static void t_every_verdict_has_its_class(ctest_t *t) {
    for (int verdict = 0; verdict < VERDICT_COUNT; verdict++) {
        CHECK_EQ_I64(t, tokencheck_class((tokencheck_verdict_t)verdict), expected_classes[verdict]);
    }
}

static void t_a_value_past_the_last_verdict_is_forged(ctest_t *t) {
    CHECK_EQ_I64(t, tokencheck_class((tokencheck_verdict_t)VERDICT_COUNT), TOKENCHECK_FORGED);
    CHECK_EQ_I64(t, tokencheck_class((tokencheck_verdict_t)1000), TOKENCHECK_FORGED);
}

static void t_only_ok_passes_in_either_mode(ctest_t *t) {
    size_t passing = 0;
    for (int verdict = 0; verdict <= VERDICT_COUNT; verdict++) {
        passing += tokencheck_class((tokencheck_verdict_t)verdict) == TOKENCHECK_PASS;
    }
    CHECK_EQ_U64(t, passing, 1);
}

static void t_the_fixture_config_is_ok(ctest_t *t) {
    CHECK(t, tokencheck_config_ok(tkfx_config()));
    CHECK(t, !tokencheck_config_ok(NULL));
}

static void t_an_issuer_that_keywire_refuses_is_not_ok(ctest_t *t) {
    core_str_t audience = tkfx_view(tkfx_audience);
    CHECK(t, !config_ok_with("http://club-team.example.net", audience));
    CHECK(t, !config_ok_with("https://club-team.example.net/", audience));
    CHECK(t, !config_ok_with("https://club-team.example.net:443", audience));
    CHECK(t, !config_ok_with("https://", audience));
    CHECK(t, !config_ok_with("", audience));
}

static void t_an_audience_of_1_to_128_printable_bytes_is_ok(ctest_t *t) {
    CHECK(t, audience_of(1, 'a'));
    CHECK(t, audience_of(TOKENCHECK_AUDIENCE_MAX, '~'));
    CHECK(t, audience_of(TOKENCHECK_AUDIENCE_MAX, '!'));
    CHECK(t, !audience_of(TOKENCHECK_AUDIENCE_MAX + 1, 'a'));
    CHECK(t, !audience_of(0, 'a'));
}

static void t_an_audience_with_a_space_control_or_high_byte_is_not_ok(ctest_t *t) {
    CHECK(t, !audience_of(4, ' '));
    CHECK(t, !audience_of(4, '\x7f'));
    CHECK(t, !audience_of(4, '\x80'));
    CHECK(t, !audience_of(4, '\0'));
    CHECK(t, !config_ok_with(tkfx_issuer, (core_str_t){NULL, 4}));
}

CTEST_SUITE("tokencheck_verdict", {"every_verdict_has_its_word", t_every_verdict_has_its_word},
            {"a_value_past_the_last_verdict_is_unknown", t_a_value_past_the_last_verdict_is_unknown},
            {"every_verdict_has_its_class", t_every_verdict_has_its_class},
            {"a_value_past_the_last_verdict_is_forged", t_a_value_past_the_last_verdict_is_forged},
            {"only_ok_passes_in_either_mode", t_only_ok_passes_in_either_mode},
            {"the_fixture_config_is_ok", t_the_fixture_config_is_ok},
            {"an_issuer_that_keywire_refuses_is_not_ok", t_an_issuer_that_keywire_refuses_is_not_ok},
            {"an_audience_of_1_to_128_printable_bytes_is_ok", t_an_audience_of_1_to_128_printable_bytes_is_ok},
            {"an_audience_with_a_space_control_or_high_byte_is_not_ok",
             t_an_audience_with_a_space_control_or_high_byte_is_not_ok})
