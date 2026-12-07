#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/caller/caller.h"
#include "lib/view/caller/tests/kit.h"

enum { BYTE_VALUES = 256, ASCII_CASE_BIT = 0x20 };

static core_str_t span(const char *bytes, size_t length) {
    return (core_str_t){bytes, length};
}

static void t_equal_ignores_ascii_case(ctest_t *test) {
    CHECK(test, caller_email_equal(caller_kit_text("Ada@Club.Example"), caller_kit_text("ada@club.example")));
    CHECK(test, caller_email_equal(caller_kit_text("ADA@CLUB.EXAMPLE"), caller_kit_text("ada@club.example")));
    CHECK(test, caller_email_equal(caller_kit_text("ada@club.example"), caller_kit_text("ada@club.example")));
}

static void t_equal_compares_every_byte(ctest_t *test) {
    CHECK(test, !caller_email_equal(caller_kit_text("ada@club.example"), caller_kit_text("ada@club.exampla")));
    CHECK(test, !caller_email_equal(caller_kit_text("ada@club.example"), caller_kit_text("ada@club.example ")));
    CHECK(test, !caller_email_equal(caller_kit_text(" ada@club.example"), caller_kit_text("ada@club.example")));
    CHECK(test, !caller_email_equal(span("a\0b", 3), span("a\0c", 3)));
    CHECK(test, caller_email_equal(span("a\0B", 3), span("a\0b", 3)));
}

static void t_equal_folds_only_ascii_letters(ctest_t *test) {
    for (unsigned value = 0; value < BYTE_VALUES; value++) {
        char left = (char)value;
        char right = (char)(value ^ ASCII_CASE_BIT);
        bool letter = (value >= 'A' && value <= 'Z') || (value >= 'a' && value <= 'z');
        CHECK(test, caller_email_equal(span(&left, 1), span(&right, 1)) == letter);
        CHECK(test, caller_email_equal(span(&left, 1), span(&left, 1)));
    }
}

static void t_equal_keeps_non_ascii_bytes_apart(ctest_t *test) {
    CHECK(test, !caller_email_equal(caller_kit_text("\xc3\x89va@club.example"), caller_kit_text("\xc3\xa9va@club.example")));
    CHECK(test, !caller_email_equal(caller_kit_text("\xc3\x89VA@club.example"), caller_kit_text("\xc3\xa9va@club.example")));
    CHECK(test, caller_email_equal(caller_kit_text("\xc3\xa9VA@club.example"), caller_kit_text("\xc3\xa9va@club.example")));
}

static void t_equal_needs_equal_lengths(ctest_t *test) {
    CHECK(test, !caller_email_equal(caller_kit_text("ada@club.example"), caller_kit_text("ada@club.exampl")));
    CHECK(test, !caller_email_equal(caller_kit_text(""), caller_kit_text("a")));
    CHECK(test, caller_email_equal(caller_kit_text(""), caller_kit_text("")));
    CHECK(test, caller_email_equal(span(NULL, 0), caller_kit_text("")));
}

static void t_equal_reads_no_byte_past_either_length(ctest_t *test) {
    static const char longer[] = "ada@club.example.more";
    CHECK(test, caller_email_equal(span(longer, 16), caller_kit_text("ADA@club.example")));
    CHECK(test, !caller_email_equal(span(NULL, 3), span(NULL, 3)));
    CHECK(test, !caller_email_equal(span(NULL, 3), caller_kit_text("abc")));
    CHECK(test, !caller_email_equal(caller_kit_text("abc"), span(NULL, 3)));
}

static void t_reserved_is_the_service_email_in_any_ascii_case(ctest_t *test) {
    CHECK(test, caller_email_reserved(caller_kit_text(kit_service_email), caller_kit_text(kit_service_email)));
    CHECK(test, caller_email_reserved(caller_kit_text("READER@Service.Example"), caller_kit_text(kit_service_email)));
    CHECK(test, caller_email_reserved(caller_kit_text(kit_service_email), caller_kit_text("READER@Service.Example")));
    CHECK(test, !caller_email_reserved(caller_kit_text(kit_person_email), caller_kit_text(kit_service_email)));
    CHECK(test, !caller_email_reserved(caller_kit_text("reader@service.example."), caller_kit_text(kit_service_email)));
    CHECK(test, !caller_email_reserved(caller_kit_text(kit_person_email), caller_kit_text("")));
}

CTEST_SUITE("caller_email", {"equal_ignores_ascii_case", t_equal_ignores_ascii_case},
            {"equal_compares_every_byte", t_equal_compares_every_byte},
            {"equal_folds_only_ascii_letters", t_equal_folds_only_ascii_letters},
            {"equal_keeps_non_ascii_bytes_apart", t_equal_keeps_non_ascii_bytes_apart},
            {"equal_needs_equal_lengths", t_equal_needs_equal_lengths},
            {"equal_reads_no_byte_past_either_length", t_equal_reads_no_byte_past_either_length},
            {"reserved_is_the_service_email_in_any_ascii_case", t_reserved_is_the_service_email_in_any_ascii_case})
