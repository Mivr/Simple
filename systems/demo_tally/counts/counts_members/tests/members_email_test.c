#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

enum { LONGEST = COUNTS_MEMBER_EMAIL_MAX, BIGGEST = CALLER_EMAIL_MAX };

static char text[BIGGEST + 1];

static const char *make_email(uint32_t length, uint32_t sign_at) {
    memset(text, 'a', sizeof text);
    text[sign_at] = '@';
    text[length] = '\0';
    return text;
}

static bool refused_as_bad(const char *email) {
    uint32_t length = (uint32_t)strlen(email);
    return members_bench_ask_bytes(email, length, "") == EVTEST_OK &&
           members_bench_only_refused(email, length, CALLER_BAD_EMAIL);
}

static bool admitted_as(uint32_t person, const char *email) {
    return members_bench_ask_bytes(email, (uint32_t)strlen(email), "") == EVTEST_OK &&
           members_bench_only_known(person, email) && evtest_kit_fold_outputs(members_bench_kit()) == EVTEST_OK;
}

static void t_an_email_not_well_formed_is_refused(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, members_bench_ask_bytes(NULL, 0, ""), EVTEST_OK);
    CHECK(test, members_bench_only_refused(NULL, 0, CALLER_BAD_EMAIL));
    CHECK(test, refused_as_bad(make_email(LONGEST + 1, 10)));
    CHECK(test, refused_as_bad("plain.example.test"));
    CHECK(test, refused_as_bad("a@b@example.test"));
    CHECK(test, refused_as_bad("@example.test"));
    CHECK(test, refused_as_bad("someone@"));
    CHECK(test, refused_as_bad("@"));
    CHECK(test, refused_as_bad("some one@example.test"));
    CHECK(test, refused_as_bad("some\x7F" "one@example.test"));
    CHECK(test, refused_as_bad("tab\tone@example.test"));
    CHECK(test, refused_as_bad("caf\xC3\xA9@example.test"));
    CHECK_EQ_U64(test, members_bench_book_state()->count, 0);
}

static void t_an_email_of_the_limits_is_admitted(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK(test, admitted_as(1, make_email(LONGEST, 10)));
    CHECK(test, admitted_as(2, "!@~"));
    CHECK(test, admitted_as(3, "a@b"));
    CHECK(test, admitted_as(4, make_email(LONGEST, 1)));
    CHECK(test, admitted_as(5, make_email(LONGEST, LONGEST - 2)));
    CHECK_EQ_U64(test, members_bench_book_state()->count, 5);
}

static void t_an_email_of_254_bytes_is_refused_and_echoed(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK(test, refused_as_bad(make_email(BIGGEST, 100)));
}

CTEST_SUITE("members_email",
            {"an_email_not_well_formed_is_refused", t_an_email_not_well_formed_is_refused},
            {"an_email_of_the_limits_is_admitted", t_an_email_of_the_limits_is_admitted},
            {"an_email_of_254_bytes_is_refused_and_echoed", t_an_email_of_254_bytes_is_refused_and_echoed})
