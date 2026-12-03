#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"

static const char sign_in_case[] =
    "case sign-in\n"
    "at 1800000000\n"
    "call token:caller01 people.list {}\n"
    "call token:caller03@example.org list_people {}\n"
    "call token:expired people.list {}\n"
    "call - people.list {}\n"
    "call token:reader_reserved people.list {}\n"
    "call raw:garbage people.list {}\n";

static const char other_key_case[] =
    "case other-key\n"
    "at 1750000000\n"
    "call token:second_key_own_kid people.list {}\n"
    "call token:second_key_main_kid people.list {}\n"
    "call token:wrong_issuer people.list {}\n"
    "call token:caller02 people.list {}\n";

static const char scripted_case[] =
    "case scripted\n"
    "at 1750000000\n"
    "answer signin keys 200 other_jwks.json\n"
    "at +61\n"
    "call token:second_key_own_kid people.list {}\n"
    "call token:second_key_own_kid people.list {}\n"
    "call token:caller01 people.list {}\n";

static const char refused_keys[] = "Refused: the server cannot check sign-ins right now. Try again in a minute.";

static void t_a_fixture_token_signs_a_caller_in(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(sign_in_case), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(1), "1 0 Active people: 1.\\nperson 1: caller01; email caller01@example.org; active\\n");
    CHECK(test, newkit_line_holds(2, "person 2: caller03; email caller03@example.org; active"));
    CHECK_EQ_STR(test, newkit_line(3), "3 1 Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.");
    CHECK(test, newkit_line_starts(4, "4 1 Refused: no signed-in caller."));
    CHECK_EQ_STR(test, newkit_line(5), "5 1 Refused: this sign-in email is reserved for a service.");
    CHECK_EQ_STR(test, newkit_line(6), "6 1 http 403");
    CHECK_EQ_U64(test, hostsim_rule_used(&newkit_runner()->sim, newkit_runner()->keys_rule), 1);
    CHECK_EQ_U64(test, hostsim_exchanges(&newkit_runner()->sim), 1);
}

static void t_a_token_of_another_key_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(other_key_case), PARITY_NEW_OK);
    CHECK(test, newkit_line_starts(1, "1 1 "));
    CHECK(test, newkit_line_holds(1, refused_keys));
    CHECK_EQ_STR(test, newkit_line(2), "2 1 http 403");
    CHECK_EQ_STR(test, newkit_line(3), "3 1 http 403");
    CHECK_EQ_STR(test, newkit_line(4), "4 0 Active people: 1.\\nperson 1: caller02; email caller02@example.org; active\\n");
}

static void t_scripted_answers_reach_the_key_fetch(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(scripted_case), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(1), "1 0 ");
    CHECK(test, newkit_line_holds(2, refused_keys));
    CHECK_EQ_STR(test, newkit_line(3), "3 0 Active people: 1.\\nperson 1: caller01; email caller01@example.org; active\\n");
    CHECK(test, newkit_line_holds(4, refused_keys));
    CHECK_EQ_U64(test, newkit_runner()->counts.scripted, 1);
    CHECK_EQ_U64(test, newkit_runner()->answer_count, 0);
    CHECK_EQ_U64(test, hostsim_rule_used(&newkit_runner()->sim, newkit_runner()->keys_rule), 0);
}

static void t_an_unread_body_stops_the_case(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run("case body\nat 1750000000\nanswer signin keys 200 missing.json\nat +61\n"
                                  "call token:second_key_own_kid people.list {}\n"),
                 PARITY_NEW_E_BODY);
}

static void t_an_answer_for_another_service_is_kept(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run("case other\nat 1750000000\nanswer icash items 200 -\nticks 2\nat +61\n"
                                  "call token:second_key_own_kid people.list {}\ncall token:caller01 people.list {}\n"),
                 PARITY_NEW_OK);
    CHECK_EQ_U64(test, newkit_runner()->counts.kept, 1);
    CHECK_EQ_U64(test, newkit_runner()->counts.scripted, 0);
    CHECK_EQ_U64(test, hostsim_rule_used(&newkit_runner()->sim, newkit_runner()->keys_rule), 2);
    CHECK(test, newkit_line_starts(4, "4 0 Active people: 1."));
}

CTEST_SUITE("new_access",
            {"a_fixture_token_signs_a_caller_in", t_a_fixture_token_signs_a_caller_in},
            {"a_token_of_another_key_is_refused", t_a_token_of_another_key_is_refused},
            {"scripted_answers_reach_the_key_fetch", t_scripted_answers_reach_the_key_fetch},
            {"an_unread_body_stops_the_case", t_an_unread_body_stops_the_case},
            {"an_answer_for_another_service_is_kept", t_an_answer_for_another_service_is_kept})
