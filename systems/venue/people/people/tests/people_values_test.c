#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "systems/venue/people/people/people.h"

static char buffer[80];

static core_str_t text(const char *value) {
    return core_str_from_cstr(value);
}

static core_str_t bytes(const char *pointer, size_t length) {
    return (core_str_t){pointer, length};
}

static core_str_t repeat(const char *unit, size_t times) {
    size_t length = strlen(unit);
    memset(buffer, 0, sizeof buffer);
    for (size_t index = 0; index < times && (index + 1u) * length < sizeof buffer; index++) {
        memcpy(buffer + index * length, unit, length);
    }
    return (core_str_t){buffer, strlen(buffer)};
}

static void t_name_ok_accepts_a_64_byte_cyrillic_name(ctest_t *test) {
    core_str_t name = repeat("Д", 32);
    CHECK_EQ_U64(test, name.len, 64);
    CHECK(test, people_name_ok(name));
    CHECK(test, people_name_ok(text("Ana Example")));
    CHECK(test, people_name_ok(text("A")));
    CHECK(test, people_name_ok(text("\xF0\x9F\x8E\xB5 Example")));
}

static void t_name_ok_refuses_65_bytes(ctest_t *test) {
    CHECK(test, people_name_ok(repeat("a", 64)));
    CHECK(test, !people_name_ok(repeat("a", 65)));
    CHECK(test, !people_name_ok(repeat("Д", 33)));
}

static void t_name_ok_refuses_malformed_utf8(ctest_t *test) {
    CHECK(test, !people_name_ok(text("Ana\xC0\xAF")));
    CHECK(test, !people_name_ok(text("Ana\xE0\x80\xAF")));
    CHECK(test, !people_name_ok(text("Ana\xF0\x80\x80\xAF")));
    CHECK(test, !people_name_ok(text("Ana\xED\xA0\x80")));
    CHECK(test, !people_name_ok(text("Ana\xF4\x90\x80\x80")));
}

static void t_name_ok_refuses_truncated_and_stray_bytes(ctest_t *test) {
    CHECK(test, !people_name_ok(text("Ana\xD0")));
    CHECK(test, !people_name_ok(text("Ana\x80")));
    CHECK(test, !people_name_ok(text("Ana\xFF")));
    CHECK(test, people_name_ok(text("Ana\xED\x9F\xBF")));
    CHECK(test, people_name_ok(text("Ana\xF4\x8F\xBF\xBF")));
}

static void t_name_ok_refuses_control_bytes(ctest_t *test) {
    CHECK(test, !people_name_ok(text("Ana\x01")));
    CHECK(test, !people_name_ok(text("Ana\x1F")));
    CHECK(test, !people_name_ok(text("Ana\tExample")));
    CHECK(test, !people_name_ok(text("Ana\x7F")));
    CHECK(test, !people_name_ok(bytes("Ana\0Example", 11)));
}

static void t_name_ok_refuses_leading_and_trailing_space(ctest_t *test) {
    CHECK(test, !people_name_ok(text(" Ana")));
    CHECK(test, !people_name_ok(text("Ana ")));
    CHECK(test, !people_name_ok(text(" ")));
    CHECK(test, people_name_ok(text("Ana  Example")));
}

static void t_name_ok_refuses_empty_and_null(ctest_t *test) {
    CHECK(test, !people_name_ok(text("")));
    CHECK(test, !people_name_ok(bytes(NULL, 0)));
    CHECK(test, !people_name_ok(bytes(NULL, 3)));
}

static void t_email_ok_accepts_3_and_64_bytes(ctest_t *test) {
    core_str_t long_email;
    CHECK(test, people_email_ok(text("a@b")));
    long_email = repeat("a", 52);
    memcpy(buffer + 52, "@example.com", 12);
    long_email.len = 64;
    CHECK(test, people_email_ok(long_email));
    CHECK(test, people_email_ok(text("Ana.Example+tag@example.com")));
    CHECK(test, people_email_ok(text("!#$%&'*+-/=?^_`{|}~@example.com")));
}

static void t_email_ok_refuses_65_and_2_bytes(ctest_t *test) {
    core_str_t long_email = repeat("a", 53);
    memcpy(buffer + 53, "@example.com", 12);
    long_email.len = 65;
    CHECK(test, !people_email_ok(long_email));
    CHECK(test, !people_email_ok(text("a@")));
}

static void t_email_ok_refuses_bad_bytes_and_bad_at_signs(ctest_t *test) {
    CHECK(test, !people_email_ok(text("ana @example.com")));
    CHECK(test, !people_email_ok(text("ana.example.com")));
    CHECK(test, !people_email_ok(text("ana@@example.com")));
    CHECK(test, !people_email_ok(text("a@na@example.com")));
    CHECK(test, !people_email_ok(text("@example.com")));
    CHECK(test, !people_email_ok(text("ana@")));
}

static void t_email_ok_refuses_bytes_outside_the_printable_range(ctest_t *test) {
    CHECK(test, !people_email_ok(text("ana@ex\x80mple.com")));
    CHECK(test, !people_email_ok(text("ana@ex\x7Fmple.com")));
    CHECK(test, !people_email_ok(text("ana@ex\tmple.com")));
    CHECK(test, !people_email_ok(bytes("ana@ex\0mple.com", 15)));
}

static void t_email_ok_refuses_empty_and_null(ctest_t *test) {
    CHECK(test, !people_email_ok(text("")));
    CHECK(test, !people_email_ok(bytes(NULL, 0)));
    CHECK(test, !people_email_ok(bytes(NULL, 5)));
}

CTEST_SUITE("people_values",
            {"name_ok_accepts_a_64_byte_cyrillic_name", t_name_ok_accepts_a_64_byte_cyrillic_name},
            {"name_ok_refuses_65_bytes", t_name_ok_refuses_65_bytes},
            {"name_ok_refuses_malformed_utf8", t_name_ok_refuses_malformed_utf8},
            {"name_ok_refuses_truncated_and_stray_bytes", t_name_ok_refuses_truncated_and_stray_bytes},
            {"name_ok_refuses_control_bytes", t_name_ok_refuses_control_bytes},
            {"name_ok_refuses_leading_and_trailing_space", t_name_ok_refuses_leading_and_trailing_space},
            {"name_ok_refuses_empty_and_null", t_name_ok_refuses_empty_and_null},
            {"email_ok_accepts_3_and_64_bytes", t_email_ok_accepts_3_and_64_bytes},
            {"email_ok_refuses_65_and_2_bytes", t_email_ok_refuses_65_and_2_bytes},
            {"email_ok_refuses_bad_bytes_and_bad_at_signs", t_email_ok_refuses_bad_bytes_and_bad_at_signs},
            {"email_ok_refuses_bytes_outside_the_printable_range", t_email_ok_refuses_bytes_outside_the_printable_range},
            {"email_ok_refuses_empty_and_null", t_email_ok_refuses_empty_and_null})
