#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keywire/keywire.h"

core_str_t kwfx_example(void);
keywire_doc_rc_t kwfx_parse(core_str_t body, keywire_store_t *store, keywire_doc_stats_t *stats);

enum { ISSUER_ROOM = 300, PREFIX_BYTES = 8 };

static keywire_store_t g_store;
static keywire_doc_stats_t g_stats;
static keywire_session_t g_session;
static char g_issuer[ISSUER_ROOM];

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static bool accepted(const char *issuer) {
    core_str_t host = {NULL, 0};
    return keywire_issuer_host(view(issuer), &host);
}

static const char *issuer_with_host_of(size_t len) {
    size_t n = len < sizeof g_issuer - PREFIX_BYTES - 1 ? len : sizeof g_issuer - PREFIX_BYTES - 1;
    memcpy(g_issuer, "https://", PREFIX_BYTES);
    memset(g_issuer + PREFIX_BYTES, 'a', n);
    g_issuer[PREFIX_BYTES + n / 2] = '.';
    g_issuer[PREFIX_BYTES + n] = 0;
    return g_issuer;
}

static void t_the_host_is_viewed_after_https(ctest_t *t) {
    const char *issuer = "https://club-team.example.net";
    core_str_t host = {NULL, 0};
    CHECK(t, keywire_issuer_host(view(issuer), &host));
    CHECK_EQ_MEM(t, host.ptr, host.len, "club-team.example.net", strlen("club-team.example.net"));
    CHECK(t, host.ptr == issuer + PREFIX_BYTES);
}

static void t_hosts_of_lower_case_letters_digits_dots_and_dashes_are_accepted(ctest_t *t) {
    CHECK(t, accepted("https://a"));
    CHECK(t, accepted("https://0"));
    CHECK(t, accepted("https://a-b.c-d.example.com"));
    CHECK(t, accepted("https://team9.example.org"));
    CHECK(t, accepted("https://a..b"));
    CHECK(t, accepted(issuer_with_host_of(KEYWIRE_HOST_MAX)));
}

static void t_other_schemes_ports_paths_and_queries_are_refused(ctest_t *t) {
    CHECK(t, !accepted("http://club-team.example.net"));
    CHECK(t, !accepted("HTTPS://club-team.example.net"));
    CHECK(t, !accepted("club-team.example.net"));
    CHECK(t, !accepted("https://club-team.example.net:443"));
    CHECK(t, !accepted("https://club-team.example.net/"));
    CHECK(t, !accepted("https://club-team.example.net/cdn-cgi"));
    CHECK(t, !accepted("https://club-team.example.net?x=1"));
    CHECK(t, !accepted("https://user@club-team.example.net"));
    CHECK(t, !accepted("https://"));
    CHECK(t, !accepted(""));
}

static void t_hosts_with_bad_bytes_edges_or_length_are_refused(ctest_t *t) {
    CHECK(t, !accepted("https://Club-team.example.net"));
    CHECK(t, !accepted("https://club_team.example.net"));
    CHECK(t, !accepted("https://club team.example.net"));
    CHECK(t, !accepted("https://.example.net"));
    CHECK(t, !accepted("https://example.net."));
    CHECK(t, !accepted("https://-example.net"));
    CHECK(t, !accepted("https://example.net-"));
    CHECK(t, !accepted("https://ex\xc3\xa4mple.net"));
    CHECK(t, !accepted(issuer_with_host_of(KEYWIRE_HOST_MAX + 1)));
}

static void t_a_null_host_or_issuer_is_refused(ctest_t *t) {
    core_str_t host = {"unchanged", 9};
    CHECK(t, !keywire_issuer_host(view("https://a.example.com"), NULL));
    CHECK(t, !keywire_issuer_host((core_str_t){NULL, 12}, &host));
    CHECK(t, !keywire_issuer_host((core_str_t){NULL, 0}, &host));
    CHECK(t, !keywire_issuer_host(view("https://-"), &host));
    CHECK_EQ_MEM(t, host.ptr, host.len, "unchanged", 9);
}

static void t_a_kid_is_1_to_128_bytes_of_printable_ascii(ctest_t *t) {
    char kid[KEYWIRE_KID_BYTES + 1];
    memset(kid, '!', sizeof kid);
    CHECK(t, keywire_kid_ok(view("5c1f0e7a")));
    CHECK(t, keywire_kid_ok(view("~")));
    CHECK(t, keywire_kid_ok((core_str_t){kid, KEYWIRE_KID_BYTES}));
    CHECK(t, !keywire_kid_ok((core_str_t){kid, KEYWIRE_KID_BYTES + 1}));
    CHECK(t, !keywire_kid_ok(view("")));
    CHECK(t, !keywire_kid_ok((core_str_t){NULL, 0}));
    CHECK(t, !keywire_kid_ok((core_str_t){NULL, 3}));
    CHECK(t, !keywire_kid_ok(view("a b")));
    CHECK(t, !keywire_kid_ok(view("a\x7f")));
    CHECK(t, !keywire_kid_ok(view("a\x1f")));
    CHECK(t, !keywire_kid_ok(view("\xc3\xa9")));
    CHECK(t, !keywire_kid_ok((core_str_t){"a\0b", 3}));
}

static void t_find_gives_the_key_with_the_same_kid(ctest_t *t) {
    CHECK_EQ_I64(t, kwfx_parse(kwfx_example(), &g_store, &g_stats), KEYWIRE_OK);
    CHECK(t, keywire_find(&g_store, view("5c1f0e7a")) == &g_store.key[0].key);
    CHECK(t, keywire_find(&g_store, view("9d22a6b1")) == &g_store.key[1].key);
}

static void t_find_gives_null_for_no_match_or_a_bad_store(ctest_t *t) {
    CHECK_EQ_I64(t, kwfx_parse(kwfx_example(), &g_store, &g_stats), KEYWIRE_OK);
    CHECK(t, keywire_find(&g_store, view("5c1f0e7")) == NULL);
    CHECK(t, keywire_find(&g_store, view("5c1f0e7a0")) == NULL);
    CHECK(t, keywire_find(&g_store, view("5C1F0E7A")) == NULL);
    CHECK(t, keywire_find(&g_store, view("")) == NULL);
    CHECK(t, keywire_find(&g_store, (core_str_t){NULL, 8}) == NULL);
    CHECK(t, keywire_find(NULL, view("5c1f0e7a")) == NULL);
    g_store.n_keys = 1;
    CHECK(t, keywire_find(&g_store, view("9d22a6b1")) == NULL);
    g_store.n_keys = KEYWIRE_KEYS_CAP + 1;
    CHECK(t, keywire_find(&g_store, view("5c1f0e7a")) == NULL);
}

static void t_store_is_the_store_inside_the_session(ctest_t *t) {
    CHECK(t, keywire_store(&g_session) == &g_session.store);
    CHECK(t, keywire_store(NULL) == NULL);
}

CTEST_SUITE("keywire_host", {"the_host_is_viewed_after_https", t_the_host_is_viewed_after_https},
            {"hosts_of_lower_case_letters_digits_dots_and_dashes_are_accepted",
             t_hosts_of_lower_case_letters_digits_dots_and_dashes_are_accepted},
            {"other_schemes_ports_paths_and_queries_are_refused", t_other_schemes_ports_paths_and_queries_are_refused},
            {"hosts_with_bad_bytes_edges_or_length_are_refused", t_hosts_with_bad_bytes_edges_or_length_are_refused},
            {"a_null_host_or_issuer_is_refused", t_a_null_host_or_issuer_is_refused},
            {"a_kid_is_1_to_128_bytes_of_printable_ascii", t_a_kid_is_1_to_128_bytes_of_printable_ascii},
            {"find_gives_the_key_with_the_same_kid", t_find_gives_the_key_with_the_same_kid},
            {"find_gives_null_for_no_match_or_a_bad_store", t_find_gives_null_for_no_match_or_a_bad_store},
            {"store_is_the_store_inside_the_session", t_store_is_the_store_inside_the_session})
