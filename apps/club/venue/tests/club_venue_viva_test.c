#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "ctest/ctest.h"

static viva_config_set config;

static core_str_t text_of(const char *text) { return text == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(text); }

static club_venue_refusal parse(const char *terminals, const char *from) {
    return club_venue_viva(text_of(terminals), text_of(from), &config);
}

static bool refused_as(const char *terminals, const char *from, uint8_t rule, uint8_t key) {
    static viva_config_set zero;
    club_venue_refusal refusal = parse(terminals, from);
    return refusal.rule == rule && refusal.key == key && memcmp(&config, &zero, sizeof zero) == 0;
}

static void t_terminals_and_a_start_day_fill_the_config(ctest_t *test) {
    CHECK_EQ_U64(test, parse("16000001,16000002", "2025-01-01").rule, VENUE_OK);
    CHECK_EQ_U64(test, config.terminal_count, 2);
    CHECK_EQ_U64(test, config.terminals[0], 16000001);
    CHECK_EQ_U64(test, config.terminals[1], 16000002);
    CHECK_EQ_U64(test, config.terminals[2], 0);
    CHECK_EQ_I64(test, config.start_day, 20089);
    CHECK_EQ_U64(test, config.start_set, 1);
}

static void t_sixteen_terminals_and_the_largest_id_are_accepted(ctest_t *test) {
    CHECK_EQ_U64(test, parse("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,4294967295", NULL).rule, VENUE_OK);
    CHECK_EQ_U64(test, config.terminal_count, 16);
    CHECK_EQ_U64(test, config.terminals[15], 4294967295u);
    CHECK_EQ_U64(test, config.start_set, 0);
    CHECK_EQ_I64(test, config.start_day, 0);
}

static void t_missing_keys_are_an_unconfigured_config(ctest_t *test) {
    static viva_config_set zero;
    CHECK_EQ_U64(test, parse(NULL, NULL).rule, VENUE_OK);
    CHECK(test, memcmp(&config, &zero, sizeof zero) == 0);
    CHECK_EQ_U64(test, parse("", "").rule, VENUE_OK);
    CHECK(test, memcmp(&config, &zero, sizeof zero) == 0);
    CHECK_EQ_U64(test, parse(NULL, "1970-01-01").rule, VENUE_OK);
    CHECK_EQ_U64(test, config.terminal_count, 0);
    CHECK_EQ_U64(test, config.start_set, 1);
    CHECK_EQ_I64(test, config.start_day, 0);
}

static void t_a_terminal_list_outside_the_rules_is_refused(ctest_t *test) {
    const char *bad[] = {"0", "016000001", "4294967296", "1,,2", "1,", ",1", "x", "1 ", "18446744073709551617"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, refused_as(bad[index], "2025-01-01", VENUE_NOT_IDS, VENUE_KEY_TERMINALS));
    }
    CHECK(test, refused_as("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17", NULL, VENUE_TOO_MANY, VENUE_KEY_TERMINALS));
    CHECK(test, refused_as("7,8,7", NULL, VENUE_REPEATED, VENUE_KEY_TERMINALS));
    CHECK(test, refused_as("x", "bad", VENUE_NOT_IDS, VENUE_KEY_TERMINALS));
}

static void t_a_start_day_that_is_not_a_day_is_refused(ctest_t *test) {
    const char *bad[] = {"2025-13-01", "2025-02-30", "20250101", "2025-1-01", "2025-01-01T", "yesterday"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, refused_as("16000001", bad[index], VENUE_NOT_A_DAY, VENUE_KEY_SALES_FROM));
    }
    CHECK_EQ_U64(test, parse("16000001", "2024-02-29").rule, VENUE_OK);
}

CTEST_SUITE("club_venue_viva",
            {"terminals_and_a_start_day_fill_the_config", t_terminals_and_a_start_day_fill_the_config},
            {"sixteen_terminals_and_the_largest_id_are_accepted", t_sixteen_terminals_and_the_largest_id_are_accepted},
            {"missing_keys_are_an_unconfigured_config", t_missing_keys_are_an_unconfigured_config},
            {"a_terminal_list_outside_the_rules_is_refused", t_a_terminal_list_outside_the_rules_is_refused},
            {"a_start_day_that_is_not_a_day_is_refused", t_a_start_day_that_is_not_a_day_is_refused})
