#include <stdint.h>

#include "apps/demo/root/tests/echo.h"
#include "ctest/ctest.h"

static const char PART_OF_THE_TOKEN[] = "Rx9Tn4Vb6Hc1Kd8Mf3Pg5Js0Ya7Ue2";
static const char ESCAPED_PART[] = "\\u0052\\u0078\\u0039\\u0054\\u006e\\u0034\\u0056\\u0062\\u0036\\u0048";
static const char UPPER_HEX_PART[] = "9A7E2B6D0835";

static void t_an_answer_echoing_part_of_a_configured_secret_stores_nothing(ctest_t *test) {
    echo_check(test, PART_OF_THE_TOKEN, ECHO_INLINE);
    echo_check(test, PART_OF_THE_TOKEN, ECHO_FOR_A_BLOB);
}

static void t_an_escaped_echo_stores_nothing(ctest_t *test) {
    echo_check(test, ESCAPED_PART, ECHO_INLINE);
    echo_check(test, ESCAPED_PART, ECHO_FOR_A_BLOB);
}

static void t_an_upper_case_hex_echo_stores_nothing(ctest_t *test) {
    echo_check(test, UPPER_HEX_PART, ECHO_INLINE);
    echo_check(test, UPPER_HEX_PART, ECHO_FOR_A_BLOB);
}

CTEST_SUITE("echo",
            {"an_answer_echoing_part_of_a_configured_secret_stores_nothing",
             t_an_answer_echoing_part_of_a_configured_secret_stores_nothing},
            {"an_escaped_echo_stores_nothing", t_an_escaped_echo_stores_nothing},
            {"an_upper_case_hex_echo_stores_nothing", t_an_upper_case_hex_echo_stores_nothing})
