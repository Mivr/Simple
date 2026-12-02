#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credidx.h"

static cred_index g_index;

static bool found_in(const char *value, const char *text) {
    credidx_build_one(&g_index, value);
    return credidx_finds(&g_index, text);
}

static void t_index_finds_an_escaped_echo(ctest_t *test) {
    CHECK(test, found_in("FakeTok3n-not-real", "{\"m\":\"bad Fake\\u0054ok3n\"}"));
    CHECK(test, found_in("FakeTok3n-not-real", "not json: Fake\\u0054ok3n"));
    CHECK(test, !found_in("FakeTok3n-not-real", "{\"m\":\"bad Fake\\u0054ok\"}"));
    CHECK(test, found_in("https://fake.example/tok3n", "{\"u\":\"s:\\/\\/fake.ex\"}"));
    CHECK(test, found_in("https://fake.example/tok3n", "broken { s:\\/\\/fake.ex"));
    CHECK(test, found_in("say\"hello-world", "{\"m\":\"say\\\"hello\"}"));
    CHECK(test, found_in("dir\\path-to-key", "{\"m\":\"dir\\\\path-t\"}"));
    CHECK(test, found_in("fake\xF0\x9F\x98\x80tok", "{\"m\":\"fake\\ud83d\\ude00tok\"}"));
    CHECK(test, found_in("fake\xF0\x9F\x98\x80tok", "fake\\uD83D\\uDE00tok"));
    CHECK(test, found_in("xy\xF0\x9F\x98\x80tok", "<xy\\ud83d\\ude00to>"));
    CHECK(test, !found_in("xy\xF0\x9F\x98\x80tok", "<y\\ud83d\\ude00to>"));
    CHECK(test, found_in("caf\xC3\xA9-cr\xC3\xA8me", "{\"m\":\"caf\\u00e9-cr\\u00E8me\"}"));
    CHECK(test, found_in("\xE2\x82\xAC" "12345", "\\u20ac12345"));
}

static void t_index_decodes_every_short_escape(ctest_t *test) {
    CHECK(test, found_in("line1\nline2", "\"line1\\nline2\""));
    CHECK(test, found_in("tab\tbed-x", "\"tab\\tbed-x\""));
    CHECK(test, found_in("back\bspace", "\"back\\bspace\""));
    CHECK(test, found_in("form\ffeed", "\"form\\ffeed\""));
    CHECK(test, found_in("carr\rret", "\"carr\\rret\""));
    CHECK(test, found_in("nul\x01zz-x", "\"nul\\u0001zz-x\""));
    CHECK(test, !found_in("line1\nline2", "\"line1\\tline2\""));
    CHECK(test, !found_in("line1\nline2", "\"line1nline2\""));
}

static void t_index_finds_a_run_an_escaped_letter_or_digit_completes(ctest_t *test) {
    CHECK(test, found_in("1234567890123", "{\"n\":\"12345678901\\u0032\"}"));
    CHECK(test, !found_in("1234567890123", "{\"n\":\"12345678901\"}"));
    CHECK(test, !found_in("1234567890123", "{\"n\":\"2345678901\\u0032\"}"));
    CHECK(test, found_in("0123456789abcdef", "\"3456789\\u0041bc\""));
    CHECK(test, found_in("0123456789ABCDEF", "\"\\u003123456789\\u0041\""));
    CHECK(test, !found_in("0123456789abcdef", "\"12345678\\u0041\""));
    CHECK(test, found_in("Kxyz-Lmnop", "\"Kxyz-Lm\\u006Ep\""));
    CHECK(test, !found_in("Kxyz-Lmnop", "\"xyz-Lm\\u006E\""));
}

static void t_index_keeps_a_lone_surrogate_as_written(ctest_t *test) {
    CHECK(test, !found_in("fake\xED\xA0\xBDtok3n", "fake\\ud83dtok3n"));
    CHECK(test, found_in("ud83dtok3n", "fake\\ud83dtok3n"));
    CHECK(test, found_in("\\ud83dtok3n", "fake\\ud83dtok3n"));
    CHECK(test, found_in("\\udc00Fake", "\\udc00Fake"));
    CHECK(test, found_in("Lm\\ud800AB", "Lm\\ud800\\u0041B"));
    CHECK(test, found_in("d800ABcdefg", "Lm\\ud800\\u0041Bcdefg"));
    CHECK(test, found_in("\\ud800\xF0\x90\x80\x80" "x", "\\ud800\\ud800\\udc00x"));
}

static void t_index_finds_runs_around_malformed_escapes(ctest_t *test) {
    CHECK(test, found_in("FakeTok3n-not-real", "\\xFakeTok3n-not"));
    CHECK(test, found_in("FakeTok3n-not-real", "\\u12G4FakeTok3n-not"));
    CHECK(test, found_in("FakeTok3n-not-real", "FakeTok3n-not\\"));
    CHECK(test, found_in("FakeTok3n-not-real", "FakeTok3n-not\\u12"));
    CHECK(test, found_in("\\q-fake-tok", "<\\q-fake-t>"));
    CHECK(test, found_in("u12G4FakeT", "\\u12G4FakeT"));
    CHECK(test, found_in("\\u12G4Fake", "\\u12G4Fake"));
    CHECK(test, !found_in("FakeTok3n-not-real", "\\u"));
    CHECK(test, !found_in("FakeTok3n-not-real", "\\"));
    CHECK(test, !found_in("FakeTok3n-not-real", "\\u004"));
    CHECK(test, found_in("FakeTok3n-not-real", "\\\\\\FakeTok3n-not"));
    CHECK(test, found_in("FakeTok3n-not-real", "\\\\\\u0046akeTok3"));
}

static void t_index_reads_the_stored_bytes_beside_the_unescaped(ctest_t *test) {
    CHECK(test, found_in("a\\u0041bcdefgh", "x a\\u0041bcde y"));
    CHECK(test, found_in("aAbcdefgh", "x a\\u0041bcdefg y"));
    CHECK(test, found_in("\\\"quoted\\\"", "\\\"quoted\\\""));
    CHECK(test, found_in("\"quoted\"", "\\\"quoted\\\""));
    CHECK(test, !found_in("\"quoted\"", "\\\"quote"));
}

CTEST_SUITE("cred_index_escape", {"index_finds_an_escaped_echo", t_index_finds_an_escaped_echo},
            {"index_decodes_every_short_escape", t_index_decodes_every_short_escape},
            {"index_finds_a_run_an_escaped_letter_or_digit_completes", t_index_finds_a_run_an_escaped_letter_or_digit_completes},
            {"index_keeps_a_lone_surrogate_as_written", t_index_keeps_a_lone_surrogate_as_written},
            {"index_finds_runs_around_malformed_escapes", t_index_finds_runs_around_malformed_escapes},
            {"index_reads_the_stored_bytes_beside_the_unescaped", t_index_reads_the_stored_bytes_beside_the_unescaped})
