#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"

core_str_t pfx_s(const char *c);
uint32_t pfx_person(people_slice_t *s, const char *name, const char *email);

static people_slice_t g_s;
static char g_buf[80];

static core_str_t repeat(const char *unit, size_t times) {
    size_t n = strlen(unit), i;
    memset(g_buf, 0, sizeof g_buf);
    for (i = 0; i < times && (i + 1) * n < sizeof g_buf; i++) memcpy(g_buf + i * n, unit, n);
    return (core_str_t){g_buf, strlen(g_buf)};
}

static core_str_t bytes(const char *p, size_t n) {
    return (core_str_t){p, n};
}

static void t_name_ok_accepts_a_64_byte_cyrillic_name(ctest_t *t) {
    core_str_t name = repeat("Д", 32);
    CHECK_EQ_U64(t, name.len, 64);
    CHECK(t, people_name_ok(name));
    CHECK(t, people_name_ok(pfx_s("Ana Example")));
    CHECK(t, people_name_ok(pfx_s("A")));
    CHECK(t, people_name_ok(pfx_s("\xF0\x9F\x8E\xB5 Example")));
}

static void t_name_ok_refuses_65_bytes(ctest_t *t) {
    CHECK(t, people_name_ok(repeat("a", 64)));
    CHECK(t, !people_name_ok(repeat("a", 65)));
    CHECK(t, !people_name_ok(repeat("Д", 33)));
}

static void t_name_ok_refuses_malformed_utf8(ctest_t *t) {
    CHECK(t, !people_name_ok(pfx_s("Ana\xC0\xAF")));
    CHECK(t, !people_name_ok(pfx_s("Ana\xE0\x80\xAF")));
    CHECK(t, !people_name_ok(pfx_s("Ana\xF0\x80\x80\xAF")));
    CHECK(t, !people_name_ok(pfx_s("Ana\xED\xA0\x80")));
    CHECK(t, !people_name_ok(pfx_s("Ana\xF4\x90\x80\x80")));
    CHECK(t, !people_name_ok(pfx_s("Ana\xD0")));
    CHECK(t, !people_name_ok(pfx_s("Ana\x80")));
    CHECK(t, !people_name_ok(pfx_s("Ana\xFF")));
    CHECK(t, people_name_ok(pfx_s("Ana\xED\x9F\xBF")));
    CHECK(t, people_name_ok(pfx_s("Ana\xF4\x8F\xBF\xBF")));
}

static void t_name_ok_refuses_control_bytes(ctest_t *t) {
    CHECK(t, !people_name_ok(pfx_s("Ana\x01")));
    CHECK(t, !people_name_ok(pfx_s("Ana\x1F")));
    CHECK(t, !people_name_ok(pfx_s("Ana\tExample")));
    CHECK(t, !people_name_ok(pfx_s("Ana\x7F")));
    CHECK(t, !people_name_ok(bytes("Ana\0Example", 11)));
}

static void t_name_ok_refuses_leading_and_trailing_space(ctest_t *t) {
    CHECK(t, !people_name_ok(pfx_s(" Ana")));
    CHECK(t, !people_name_ok(pfx_s("Ana ")));
    CHECK(t, !people_name_ok(pfx_s(" ")));
    CHECK(t, people_name_ok(pfx_s("Ana  Example")));
}

static void t_name_ok_refuses_empty_and_null(ctest_t *t) {
    CHECK(t, !people_name_ok(pfx_s("")));
    CHECK(t, !people_name_ok(bytes(NULL, 0)));
    CHECK(t, !people_name_ok(bytes(NULL, 3)));
}

static void t_email_ok_accepts_3_and_64_bytes(ctest_t *t) {
    core_str_t long_email;
    CHECK(t, people_email_ok(pfx_s("a@b")));
    long_email = repeat("a", 52);
    memcpy(g_buf + 52, "@example.com", 12);
    long_email.len = 64;
    CHECK(t, people_email_ok(long_email));
    CHECK(t, people_email_ok(pfx_s("Ana.Example+tag@example.com")));
    CHECK(t, people_email_ok(pfx_s("!#$%&'*+-/=?^_`{|}~@example.com")));
}

static void t_email_ok_refuses_65_and_2_bytes(ctest_t *t) {
    core_str_t long_email = repeat("a", 53);
    memcpy(g_buf + 53, "@example.com", 12);
    long_email.len = 65;
    CHECK(t, !people_email_ok(long_email));
    CHECK(t, !people_email_ok(pfx_s("a@")));
}

static void t_email_ok_refuses_bad_bytes_and_bad_at_signs(ctest_t *t) {
    CHECK(t, !people_email_ok(pfx_s("ana @example.com")));
    CHECK(t, !people_email_ok(pfx_s("ana.example.com")));
    CHECK(t, !people_email_ok(pfx_s("ana@@example.com")));
    CHECK(t, !people_email_ok(pfx_s("a@na@example.com")));
    CHECK(t, !people_email_ok(pfx_s("@example.com")));
    CHECK(t, !people_email_ok(pfx_s("ana@")));
    CHECK(t, !people_email_ok(pfx_s("ana@ex\x80mple.com")));
    CHECK(t, !people_email_ok(pfx_s("ana@ex\x7Fmple.com")));
    CHECK(t, !people_email_ok(pfx_s("ana@ex\tmple.com")));
    CHECK(t, !people_email_ok(bytes("ana@ex\0mple.com", 15)));
}

static void t_email_ok_refuses_empty_and_null(ctest_t *t) {
    CHECK(t, !people_email_ok(pfx_s("")));
    CHECK(t, !people_email_ok(bytes(NULL, 0)));
    CHECK(t, !people_email_ok(bytes(NULL, 5)));
}

static void t_email_equality_folds_ascii_letters_only(ctest_t *t) {
    memset(&g_s, 0, sizeof g_s);
    CHECK_EQ_U64(t, pfx_person(&g_s, "Ana Example", "Ana.Ex@Example.com"), 1);
    CHECK_EQ_U64(t, pfx_person(&g_s, "Bracket Example", "a[b@example.com"), 2);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("aNA.eX@eXAMPLE.COM")), 1);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("ana.ex@example.com")), 1);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("a{b@example.com")), 0);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("a[b@example.com")), 2);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("a[b@example.co")), 0);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("ana.ex`example.com")), 0);
}

CTEST_SUITE("people_values",
    {"name_ok_accepts_a_64_byte_cyrillic_name", t_name_ok_accepts_a_64_byte_cyrillic_name},
    {"name_ok_refuses_65_bytes", t_name_ok_refuses_65_bytes},
    {"name_ok_refuses_malformed_utf8", t_name_ok_refuses_malformed_utf8},
    {"name_ok_refuses_control_bytes", t_name_ok_refuses_control_bytes},
    {"name_ok_refuses_leading_and_trailing_space", t_name_ok_refuses_leading_and_trailing_space},
    {"name_ok_refuses_empty_and_null", t_name_ok_refuses_empty_and_null},
    {"email_ok_accepts_3_and_64_bytes", t_email_ok_accepts_3_and_64_bytes},
    {"email_ok_refuses_65_and_2_bytes", t_email_ok_refuses_65_and_2_bytes},
    {"email_ok_refuses_bad_bytes_and_bad_at_signs", t_email_ok_refuses_bad_bytes_and_bad_at_signs},
    {"email_ok_refuses_empty_and_null", t_email_ok_refuses_empty_and_null},
    {"email_equality_folds_ascii_letters_only", t_email_equality_folds_ascii_letters_only})
