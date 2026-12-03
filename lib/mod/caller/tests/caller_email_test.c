#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/tests/caller_bench.h"
#include "lib/view/caller/caller.h"

enum { ADA = 11, BEN = 22, BYTE_VALUES = 256 };

static const char ada_email[] = "ada@club.example";
static const char service_email[] = "invoices@service.example";

static bool some_entry_equals(core_str_t email) {
    const caller_emails *held = caller_bench_emails();
    for (uint32_t index = 0; index < held->count; index++) {
        core_str_t entry = {held->entries[index].email, held->entries[index].email_bytes};
        if (caller_email_equal(entry, email)) return true;
    }
    return false;
}

static void t_an_empty_email_is_never_admitted(ctest_t *test) {
    static const caller_emails zero;
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ""), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 1);
    CHECK(test, memcmp(caller_bench_emails()->entries, zero.entries, sizeof zero.entries) == 0);
    CHECK_EQ_U64(test, caller_bench_find_text(""), CALLER_BENCH_NOBODY);
    CHECK(test, !some_entry_equals((core_str_t){"", 0}));
    CHECK(test, !some_entry_equals((core_str_t){NULL, 0}));
}

static void t_an_empty_email_finds_nobody_when_other_people_are_held(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ""), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text(""), CALLER_BENCH_NOBODY);
    CHECK(test, !some_entry_equals((core_str_t){"", 0}));
    CHECK_EQ_U64(test, caller_bench_emails()->count, 1);
}

static void t_an_empty_email_for_a_held_person_keeps_the_old_entry(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(ADA, ""), EVTEST_OK);
    CHECK(test, caller_bench_holds(ADA, ada_email));
    CHECK_EQ_U64(test, caller_bench_emails()->count, 1);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 1);
}

static void t_a_stored_empty_email_is_not_admitted_either(ctest_t *test) {
    static caller_bench_record record;
    caller_bench_known_record(&record, ADA, "", 0);
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_fold(CALLER_BENCH_KNOWN, &record, true), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 1);
}

static void t_an_email_differing_only_in_ascii_case_finds_the_same_person(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text("ADA@CLUB.EXAMPLE"), ADA);
    CHECK_EQ_U64(test, caller_bench_find_text("Ada@Club.Example"), ADA);
    CHECK_EQ_U64(test, caller_bench_find_text("aDa@cLuB.eXaMpLe"), ADA);
}

static void t_the_same_email_in_two_cases_is_one_entry_for_the_last_person(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, "Ada@Club.Example"), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, "ada@club.example"), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 1);
    CHECK_EQ_U64(test, caller_bench_find_text("ADA@club.example"), BEN);
}

static void t_an_email_differing_in_a_non_ascii_byte_finds_nobody(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, "\xc3\xa9va@club.example"), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text("\xc3\xa9va@club.example"), ADA);
    CHECK_EQ_U64(test, caller_bench_find_text("\xc3\x89va@club.example"), CALLER_BENCH_NOBODY);
    CHECK_EQ_U64(test, caller_bench_find_text("\xc3\xa9VA@CLUB.EXAMPLE"), ADA);
    CHECK_EQ_U64(test, caller_bench_find_text("eva@club.example"), CALLER_BENCH_NOBODY);
}

static void t_two_non_ascii_spellings_are_two_people(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, "\xc3\xa9va@club.example"), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, "\xc3\x89va@club.example"), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 2);
    CHECK_EQ_U64(test, caller_bench_find_text("\xc3\xa9va@club.example"), ADA);
    CHECK_EQ_U64(test, caller_bench_find_text("\xc3\x89va@club.example"), BEN);
}

static bool finds_as_the_rule_says(unsigned stored, unsigned probe) {
    unsigned char asked = (unsigned char)probe;
    bool same = stored == probe || (stored >= 'A' && stored <= 'Z' && probe == stored + 32u) ||
                (stored >= 'a' && stored <= 'z' && probe + 32u == stored);
    return caller_bench_find_bytes(&asked, 1) == (same ? ADA : CALLER_BENCH_NOBODY);
}

static void t_only_the_ascii_letters_compare_without_case(ctest_t *test) {
    unsigned wrong = 0;
    CHECK(test, caller_bench_open());
    for (unsigned stored = 0; stored < BYTE_VALUES; stored++) {
        unsigned char held = (unsigned char)stored;
        CHECK_EQ_I64(test, caller_bench_known_bytes(ADA, &held, 1), EVTEST_OK);
        for (unsigned probe = 0; probe < BYTE_VALUES; probe++) {
            if (!finds_as_the_rule_says(stored, probe)) wrong++;
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 1);
}

static void t_an_email_is_not_trimmed_and_a_nul_byte_is_a_byte(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known_bytes(ADA, "a\0b@club.example", 16), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_bytes("a\0b@club.example", 16), ADA);
    CHECK_EQ_U64(test, caller_bench_find_bytes("a\0B@CLUB.example", 16), ADA);
    CHECK_EQ_U64(test, caller_bench_find_bytes("a\0c@club.example", 16), CALLER_BENCH_NOBODY);
    CHECK_EQ_U64(test, caller_bench_find_bytes("a", 1), CALLER_BENCH_NOBODY);
    CHECK_EQ_U64(test, caller_bench_find_text(" a@club.example"), CALLER_BENCH_NOBODY);
}

static void t_a_longer_or_shorter_email_finds_nobody(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text("ada@club.exampl"), CALLER_BENCH_NOBODY);
    CHECK_EQ_U64(test, caller_bench_find_text("ada@club.example "), CALLER_BENCH_NOBODY);
    CHECK_EQ_U64(test, caller_bench_find_text("xada@club.example"), CALLER_BENCH_NOBODY);
}

static caller_admission enforce_with(const char *email) {
    caller_check check = {.present = 1, .checked = 1, .verdict = 0, .verdict_class = 0, .mode = 1, .identity = 1};
    caller_parts parts = {.email = {email, strlen(email)}};
    return caller_admit(&check, &parts, (core_str_t){service_email, sizeof service_email - 1u});
}

static void t_a_reserved_email_is_held_like_any_other_and_admission_refuses_it_first(ctest_t *test) {
    caller_admission admission = enforce_with("Invoices@Service.Example");
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, service_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text(service_email), ADA);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 0);
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_REFUSED);
    CHECK_EQ_U64(test, admission.email.len, 0);
    CHECK(test, admission.refusal.len > 0u);
}

static void t_an_ordinary_email_is_admitted_and_found_with_the_same_equality(ctest_t *test) {
    caller_admission admission = enforce_with("ADA@club.example");
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_EMAIL);
    CHECK_EQ_U64(test, caller_bench_find(admission.email), ADA);
}

CTEST_SUITE("caller_email",
            {"an_empty_email_is_never_admitted", t_an_empty_email_is_never_admitted},
            {"an_empty_email_finds_nobody_when_other_people_are_held",
             t_an_empty_email_finds_nobody_when_other_people_are_held},
            {"an_empty_email_for_a_held_person_keeps_the_old_entry",
             t_an_empty_email_for_a_held_person_keeps_the_old_entry},
            {"a_stored_empty_email_is_not_admitted_either", t_a_stored_empty_email_is_not_admitted_either},
            {"an_email_differing_only_in_ascii_case_finds_the_same_person",
             t_an_email_differing_only_in_ascii_case_finds_the_same_person},
            {"the_same_email_in_two_cases_is_one_entry_for_the_last_person",
             t_the_same_email_in_two_cases_is_one_entry_for_the_last_person},
            {"an_email_differing_in_a_non_ascii_byte_finds_nobody",
             t_an_email_differing_in_a_non_ascii_byte_finds_nobody},
            {"two_non_ascii_spellings_are_two_people", t_two_non_ascii_spellings_are_two_people},
            {"only_the_ascii_letters_compare_without_case", t_only_the_ascii_letters_compare_without_case},
            {"an_email_is_not_trimmed_and_a_nul_byte_is_a_byte", t_an_email_is_not_trimmed_and_a_nul_byte_is_a_byte},
            {"a_longer_or_shorter_email_finds_nobody", t_a_longer_or_shorter_email_finds_nobody},
            {"a_reserved_email_is_held_and_admission_refuses_it_first",
             t_a_reserved_email_is_held_like_any_other_and_admission_refuses_it_first},
            {"an_ordinary_email_is_admitted_and_found_by_one_equality",
             t_an_ordinary_email_is_admitted_and_found_with_the_same_equality})
