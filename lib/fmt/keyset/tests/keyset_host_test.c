#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"


enum { ISSUER_ROOM = 300, PREFIX_BYTES = 8 };

static keyset_store_t g_store;
static keyset_doc_stats_t g_stats;
static keyset_session_t g_session;
static char g_issuer[ISSUER_ROOM];

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static bool accepted(const char *issuer) {
    core_str_t host = {NULL, 0};
    return keyset_issuer_host(view(issuer), &host);
}

static const char *issuer_with_host_of(size_t len) {
    size_t count = len < sizeof g_issuer - PREFIX_BYTES - 1 ? len : sizeof g_issuer - PREFIX_BYTES - 1;
    memcpy(g_issuer, "https://", PREFIX_BYTES);
    memset(g_issuer + PREFIX_BYTES, 'a', count);
    g_issuer[PREFIX_BYTES + count / 2] = '.';
    g_issuer[PREFIX_BYTES + count] = 0;
    return g_issuer;
}

static void t_the_host_is_viewed_after_https(ctest_t *test) {
    const char *issuer = "https://club-team.example.net";
    core_str_t host = {NULL, 0};
    CHECK(test, keyset_issuer_host(view(issuer), &host));
    CHECK_EQ_MEM(test, host.ptr, host.len, "club-team.example.net", strlen("club-team.example.net"));
    CHECK(test, host.ptr == issuer + PREFIX_BYTES);
}

static void t_hosts_of_lower_case_letters_digits_dots_and_dashes_are_accepted(ctest_t *test) {
    CHECK(test, accepted("https://a"));
    CHECK(test, accepted("https://0"));
    CHECK(test, accepted("https://a-b.c-d.example.com"));
    CHECK(test, accepted("https://team9.example.org"));
    CHECK(test, accepted("https://a..b"));
    CHECK(test, accepted(issuer_with_host_of(KEYSET_HOST_MAX)));
}

static void expect_refused(ctest_t *test, const char *issuer) { CHECK_EQ_U64(test, accepted(issuer), false); }

static void t_other_schemes_ports_paths_and_queries_are_refused(ctest_t *test) {
    expect_refused(test, "http://club-team.example.net");
    expect_refused(test, "HTTPS://club-team.example.net");
    expect_refused(test, "club-team.example.net");
    expect_refused(test, "https://club-team.example.net:443");
    expect_refused(test, "https://club-team.example.net/");
    expect_refused(test, "https://club-team.example.net/cdn-cgi");
    expect_refused(test, "https://club-team.example.net?x=1");
    expect_refused(test, "https://user@club-team.example.net");
    expect_refused(test, "https://");
    expect_refused(test, "");
}

static void t_hosts_with_bad_bytes_edges_or_length_are_refused(ctest_t *test) {
    CHECK(test, !accepted("https://Club-team.example.net"));
    CHECK(test, !accepted("https://club_team.example.net"));
    CHECK(test, !accepted("https://club team.example.net"));
    CHECK(test, !accepted("https://.example.net"));
    CHECK(test, !accepted("https://example.net."));
    CHECK(test, !accepted("https://-example.net"));
    CHECK(test, !accepted("https://example.net-"));
    CHECK(test, !accepted("https://ex\xc3\xa4mple.net"));
    CHECK(test, !accepted(issuer_with_host_of(KEYSET_HOST_MAX + 1)));
}

static void t_a_null_host_or_issuer_is_refused(ctest_t *test) {
    core_str_t host = {"unchanged", 9};
    CHECK(test, !keyset_issuer_host(view("https://a.example.com"), NULL));
    CHECK(test, !keyset_issuer_host((core_str_t){NULL, 12}, &host));
    CHECK(test, !keyset_issuer_host((core_str_t){NULL, 0}, &host));
    CHECK(test, !keyset_issuer_host(view("https://-"), &host));
    CHECK_EQ_MEM(test, host.ptr, host.len, "unchanged", 9);
}

static void expect_kid(ctest_t *test, core_str_t kid, bool good) { CHECK_EQ_U64(test, keyset_kid_ok(kid), good); }

static void t_a_kid_is_1_to_128_bytes_of_printable_ascii(ctest_t *test) {
    char kid[KEYSET_KID_BYTES + 1];
    memset(kid, '!', sizeof kid);
    expect_kid(test, view("5c1f0e7a"), true);
    expect_kid(test, view("~"), true);
    expect_kid(test, (core_str_t){kid, KEYSET_KID_BYTES}, true);
    expect_kid(test, (core_str_t){kid, KEYSET_KID_BYTES + 1}, false);
    expect_kid(test, view(""), false);
    expect_kid(test, (core_str_t){NULL, 0}, false);
    expect_kid(test, (core_str_t){NULL, 3}, false);
    expect_kid(test, view("a b"), false);
    expect_kid(test, view("a\x7f"), false);
    expect_kid(test, view("a\x1f"), false);
    expect_kid(test, view("\xc3\xa9"), false);
    expect_kid(test, (core_str_t){"a\0b", 3}, false);
}

static void t_find_gives_the_key_with_the_same_kid(ctest_t *test) {
    CHECK_EQ_I64(test, ksfx_parse(ksfx_example(), &g_store, &g_stats), KEYSET_OK);
    CHECK(test, keyset_find(&g_store, view("5c1f0e7a")) == &g_store.key[0].key);
    CHECK(test, keyset_find(&g_store, view("9d22a6b1")) == &g_store.key[1].key);
}

static void t_find_gives_null_for_no_match_or_a_bad_store(ctest_t *test) {
    CHECK_EQ_I64(test, ksfx_parse(ksfx_example(), &g_store, &g_stats), KEYSET_OK);
    CHECK(test, keyset_find(&g_store, view("5c1f0e7")) == NULL);
    CHECK(test, keyset_find(&g_store, view("5c1f0e7a0")) == NULL);
    CHECK(test, keyset_find(&g_store, view("5C1F0E7A")) == NULL);
    CHECK(test, keyset_find(&g_store, view("")) == NULL);
    CHECK(test, keyset_find(&g_store, (core_str_t){NULL, 8}) == NULL);
    CHECK(test, keyset_find(NULL, view("5c1f0e7a")) == NULL);
    g_store.n_keys = 1;
    CHECK(test, keyset_find(&g_store, view("9d22a6b1")) == NULL);
    g_store.n_keys = KEYSET_KEYS_CAP + 1;
    CHECK(test, keyset_find(&g_store, view("5c1f0e7a")) == NULL);
}

static void t_store_is_the_store_inside_the_session(ctest_t *test) {
    CHECK(test, keyset_store(&g_session) == &g_session.store);
    CHECK(test, keyset_store(NULL) == NULL);
}

CTEST_SUITE("keyset_host", {"the_host_is_viewed_after_https", t_the_host_is_viewed_after_https},
            {"hosts_of_lower_case_letters_digits_dots_and_dashes_are_accepted",
             t_hosts_of_lower_case_letters_digits_dots_and_dashes_are_accepted},
            {"other_schemes_ports_paths_and_queries_are_refused", t_other_schemes_ports_paths_and_queries_are_refused},
            {"hosts_with_bad_bytes_edges_or_length_are_refused", t_hosts_with_bad_bytes_edges_or_length_are_refused},
            {"a_null_host_or_issuer_is_refused", t_a_null_host_or_issuer_is_refused},
            {"a_kid_is_1_to_128_bytes_of_printable_ascii", t_a_kid_is_1_to_128_bytes_of_printable_ascii},
            {"find_gives_the_key_with_the_same_kid", t_find_gives_the_key_with_the_same_kid},
            {"find_gives_null_for_no_match_or_a_bad_store", t_find_gives_null_for_no_match_or_a_bad_store},
            {"store_is_the_store_inside_the_session", t_store_is_the_store_inside_the_session})
