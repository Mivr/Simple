#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/old/tests/oldkit.h"

enum { TIMES = 8, CASE_TIME = 1750000000 };

static const char simulated_case[] =
    "case simulated\n"
    "at 1750000000\n"
    "call token:caller01 people.add {\"name\":\"Ann Example\",\"email\":\"ann@example.org\"}\n"
    "capture P_ID \"person \" \":\"\n"
    "ticks 3\n"
    "at +3600\n"
    "call token:caller01@example.org people.update {\"person\":$P_ID,\"name\":\"Ann B\"}\n"
    "call token:caller02 list_people {}\n"
    "at 1749000000\n"
    "call token:caller02 people.add {\"name\":\"Di Example\"}\n";

static const char twice_case[] =
    "case twice\n"
    "at 1760000000\n"
    "initialize\n"
    "call token:caller03 add_person {\"name\":\"Bo Example\"}\n"
    "ticks 2\n"
    "crash\n"
    "call - people.list {}\n"
    "call token:caller03 people.list {}\n"
    "tools/list -\n";

static char first[1 << 20];

static void t_a_case_runs_on_the_old_app_with_simulated_time(ctest_t *test) {
    int64_t times[TIMES];
    CHECK_EQ_I64(test, oldkit_run(simulated_case), PARITY_OLD_OK);
    CHECK_EQ_STR(test, oldkit_line(0), "case simulated");
    CHECK_EQ_STR(test, oldkit_line(1), "1 0 Added.\\nperson 2: Ann Example; email ann@example.org; active\\n");
    CHECK_EQ_STR(test, oldkit_line(2), "2 0 2");
    CHECK_EQ_STR(test, oldkit_line(3), "3 0 ");
    CHECK(test, oldkit_line_starts(4, "4 0 "));
    CHECK(test, oldkit_line_holds(5, "person 2: Ann B; email ann@example.org; active"));
    CHECK_EQ_U64(test, oldkit_called_times(times, TIMES), 3);
    CHECK_EQ_I64(test, times[0], CASE_TIME);
    CHECK_EQ_I64(test, times[1], CASE_TIME + 3 + 3600);
    CHECK_EQ_I64(test, times[2], CASE_TIME - 1000000);
    CHECK_EQ_U64(test, oldkit_runner()->counts.ticks, 1 + 1 + 3 + 1 + 1);
    CHECK_EQ_U64(test, oldkit_runner()->counts.key_fetches, 3);
}

static void t_same_case_twice_same_transcript(ctest_t *test) {
    size_t log_bytes;
    CHECK_EQ_I64(test, oldkit_run(twice_case), PARITY_OLD_OK);
    CHECK(test, strlen(oldkit_transcript()) < sizeof first);
    strncpy(first, oldkit_transcript(), sizeof first - 1u);
    log_bytes = oldkit_log_bytes();
    CHECK(test, log_bytes > 0);
    CHECK_EQ_I64(test, oldkit_run(twice_case), PARITY_OLD_OK);
    CHECK_EQ_STR(test, oldkit_transcript(), first);
    CHECK_EQ_U64(test, oldkit_log_bytes(), log_bytes);
    CHECK(test, oldkit_line_starts(1, "1 0 {\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"protocolVersion\":\"2025-11-25\""));
    CHECK_EQ_STR(test, oldkit_line(5), "5 1 Refused: no signed-in caller. This server answers tool calls only for requests "
                                       "that pass its sign-in proxy.");
    CHECK(test, oldkit_line_holds(6, "person 2: Bo Example; no email; active"));
    CHECK_EQ_U64(test, oldkit_runner()->counts.opens, 2);
}

static void t_keeps_the_old_log(ctest_t *test) {
    int64_t times[TIMES];
    size_t log_bytes;
    CHECK_EQ_I64(test, oldkit_run(simulated_case), PARITY_OLD_OK);
    log_bytes = oldkit_log_bytes();
    CHECK(test, log_bytes > 0);
    CHECK_EQ_I64(test, oldkit_run_again("case later\nat 1760000000\ncall token:caller04 people.list {}\n"), PARITY_OLD_OK);
    CHECK(test, oldkit_line_holds(1, "Active people: 5.\\nperson 1: caller01"));
    CHECK(test, oldkit_line_holds(1, "person 2: Ann B; email ann@example.org"));
    CHECK(test, oldkit_log_bytes() > log_bytes);
    CHECK_EQ_U64(test, oldkit_called_times(times, TIMES), 3);
}

static void t_an_unknown_token_stops_the_case(ctest_t *test) {
    CHECK_EQ_I64(test, oldkit_run("case unknown\nat 1750000000\ncall token:nobody people.list {}\n"), PARITY_OLD_E_TOKEN);
    CHECK_EQ_STR(test, oldkit_transcript(), "case unknown\n");
    CHECK_EQ_I64(test, parity_old_run(oldkit_runner(), NULL, NULL), PARITY_OLD_E_ARG);
    CHECK_EQ_STR(test, parity_old_rc_text(PARITY_OLD_E_TOKEN), "a token name the key fixture does not hold");
    CHECK_EQ_STR(test, parity_old_rc_text((parity_old_rc)99), "unknown result");
}

CTEST_SUITE("old_run",
            {"a_case_runs_on_the_old_app_with_simulated_time", t_a_case_runs_on_the_old_app_with_simulated_time},
            {"same_case_twice_same_transcript", t_same_case_twice_same_transcript},
            {"keeps_the_old_log", t_keeps_the_old_log},
            {"an_unknown_token_stops_the_case", t_an_unknown_token_stops_the_case})
