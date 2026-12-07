#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credidx.h"

typedef struct echo_case {
    const char *value;
    const char *text;
    bool found;
} echo_case;

static const echo_case g_escaped_echoes[] = {
    {"FakeTok3n-not-real", "{\"m\":\"bad Fake\\u0054ok3n\"}", true},
    {"FakeTok3n-not-real", "not json: Fake\\u0054ok3n", true},
    {"FakeTok3n-not-real", "{\"m\":\"bad Fake\\u0054ok\"}", false},
    {"https://fake.example/tok3n", "{\"u\":\"s:\\/\\/fake.ex\"}", true},
    {"https://fake.example/tok3n", "broken { s:\\/\\/fake.ex", true},
    {"say\"hello-world", "{\"m\":\"say\\\"hello\"}", true},
    {"dir\\path-to-key", "{\"m\":\"dir\\\\path-t\"}", true},
    {"fake\xF0\x9F\x98\x80tok", "{\"m\":\"fake\\ud83d\\ude00tok\"}", true},
    {"fake\xF0\x9F\x98\x80tok", "fake\\uD83D\\uDE00tok", true},
    {"xy\xF0\x9F\x98\x80tok", "<xy\\ud83d\\ude00to>", true},
    {"xy\xF0\x9F\x98\x80tok", "<y\\ud83d\\ude00to>", false},
    {"caf\xC3\xA9-cr\xC3\xA8me", "{\"m\":\"caf\\u00e9-cr\\u00E8me\"}", true},
    {"\xE2\x82\xAC" "12345", "\\u20ac12345", true}};

static const echo_case g_short_escapes[] = {
    {"line1\nline2", "\"line1\\nline2\"", true},  {"tab\tbed-x", "\"tab\\tbed-x\"", true},
    {"back\bspace", "\"back\\bspace\"", true},    {"form\ffeed", "\"form\\ffeed\"", true},
    {"carr\rret", "\"carr\\rret\"", true},        {"nul\x01zz-x", "\"nul\\u0001zz-x\"", true},
    {"line1\nline2", "\"line1\\tline2\"", false}, {"line1\nline2", "\"line1nline2\"", false}};

static const echo_case g_completing_escapes[] = {
    {"1234567890123", "{\"n\":\"12345678901\\u0032\"}", true},
    {"1234567890123", "{\"n\":\"12345678901\"}", false},
    {"1234567890123", "{\"n\":\"2345678901\\u0032\"}", false},
    {"0123456789abcdef", "\"3456789\\u0041bc\"", true},
    {"0123456789ABCDEF", "\"\\u003123456789\\u0041\"", true},
    {"0123456789abcdef", "\"12345678\\u0041\"", false},
    {"Kxyz-Lmnop", "\"Kxyz-Lm\\u006Ep\"", true},
    {"Kxyz-Lmnop", "\"xyz-Lm\\u006E\"", false}};

static const echo_case g_lone_surrogates[] = {
    {"fake\xED\xA0\xBDtok3n", "fake\\ud83dtok3n", false},
    {"ud83dtok3n", "fake\\ud83dtok3n", true},
    {"\\ud83dtok3n", "fake\\ud83dtok3n", true},
    {"\\udc00Fake", "\\udc00Fake", true},
    {"d800ABcdefg", "Lm\\ud800\\u0041Bcdefg", true},
    {"\\ud800\xF0\x90\x80\x80" "x", "\\ud800\\ud800\\udc00x", true}};

static const echo_case g_malformed_escapes[] = {
    {"FakeTok3n-not-real", "\\xFakeTok3n-not", true},
    {"FakeTok3n-not-real", "\\u12G4FakeTok3n-not", true},
    {"FakeTok3n-not-real", "FakeTok3n-not\\", true},
    {"FakeTok3n-not-real", "FakeTok3n-not\\u12", true},
    {"\\q-fake-tok", "<\\q-fake-t>", true},
    {"u12G4FakeT", "\\u12G4FakeT", true},
    {"\\u12G4Fake", "\\u12G4Fake", true},
    {"FakeTok3n-not-real", "\\u", false},
    {"FakeTok3n-not-real", "\\", false},
    {"FakeTok3n-not-real", "\\u004", false},
    {"FakeTok3n-not-real", "\\\\\\FakeTok3n-not", true},
    {"FakeTok3n-not-real", "\\\\\\u0046akeTok3", true}};

static const echo_case g_both_streams[] = {
    {"a\\u0041bcdefgh", "x a\\u0041bcde y", true},
    {"aAbcdefgh", "x a\\u0041bcdefg y", true},
    {"\\\"quoted\\\"", "\\\"quoted\\\"", true},
    {"\"quoted\"", "\\\"quoted\\\"", true},
    {"\"quoted\"", "\\\"quote", false}};

static cred_index g_index;

static size_t first_wrong(const echo_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        credidx_build_one(&g_index, cases[index].value);
        if (credidx_finds(&g_index, cases[index].text) != cases[index].found) {
            return index;
        }
    }
    return count;
}

static void t_index_finds_an_escaped_echo(ctest_t *test) {
    size_t count = sizeof g_escaped_echoes / sizeof g_escaped_echoes[0];
    CHECK_EQ_U64(test, first_wrong(g_escaped_echoes, count), count);
}

static void t_index_decodes_every_short_escape(ctest_t *test) {
    size_t count = sizeof g_short_escapes / sizeof g_short_escapes[0];
    CHECK_EQ_U64(test, first_wrong(g_short_escapes, count), count);
}

static void t_index_finds_a_run_an_escaped_letter_or_digit_completes(ctest_t *test) {
    size_t count = sizeof g_completing_escapes / sizeof g_completing_escapes[0];
    CHECK_EQ_U64(test, first_wrong(g_completing_escapes, count), count);
}

static void t_index_keeps_a_lone_surrogate_as_written(ctest_t *test) {
    size_t count = sizeof g_lone_surrogates / sizeof g_lone_surrogates[0];
    CHECK_EQ_U64(test, first_wrong(g_lone_surrogates, count), count);
}

static void t_index_finds_runs_around_malformed_escapes(ctest_t *test) {
    size_t count = sizeof g_malformed_escapes / sizeof g_malformed_escapes[0];
    CHECK_EQ_U64(test, first_wrong(g_malformed_escapes, count), count);
}

static void t_index_reads_the_stored_bytes_beside_the_unescaped(ctest_t *test) {
    size_t count = sizeof g_both_streams / sizeof g_both_streams[0];
    CHECK_EQ_U64(test, first_wrong(g_both_streams, count), count);
}

CTEST_SUITE("cred_index_escape", {"index_finds_an_escaped_echo", t_index_finds_an_escaped_echo},
            {"index_decodes_every_short_escape", t_index_decodes_every_short_escape},
            {"index_finds_a_run_an_escaped_letter_or_digit_completes", t_index_finds_a_run_an_escaped_letter_or_digit_completes},
            {"index_keeps_a_lone_surrogate_as_written", t_index_keeps_a_lone_surrogate_as_written},
            {"index_finds_runs_around_malformed_escapes", t_index_finds_runs_around_malformed_escapes},
            {"index_reads_the_stored_bytes_beside_the_unescaped", t_index_reads_the_stored_bytes_beside_the_unescaped})
