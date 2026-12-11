#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "ctest/ctest.h"

static core_str_t values[CLUB_VENUE_ICASH_KEYS];
static icash_tills_set tills;

static void set_map(const char *const texts[CLUB_VENUE_ICASH_KEYS]) {
    for (size_t key = 0; key < CLUB_VENUE_ICASH_KEYS; key++) {
        values[key] = texts[key] == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(texts[key]);
    }
}

static bool refused_as(uint8_t rule, uint8_t key) {
    static icash_tills_set zero;
    club_venue_refusal refusal = club_venue_tills(values, &tills);
    return refusal.rule == rule && refusal.key == key && memcmp(&tills, &zero, sizeof zero) == 0;
}

static bool accepted(void) { return club_venue_tills(values, &tills).rule == VENUE_OK; }

static void t_a_full_map_fills_every_list_in_order(ctest_t *test) {
    set_map((const char *const[]){"1,5", "4", "1", "3,7", "TIP-1,9001"});
    CHECK(test, accepted());
    CHECK_EQ_U64(test, tills.door_count, 2);
    CHECK_EQ_U64(test, tills.door[0], 1);
    CHECK_EQ_U64(test, tills.door[1], 5);
    CHECK_EQ_U64(test, tills.bar_count, 1);
    CHECK_EQ_U64(test, tills.bar[0], 4);
    CHECK_EQ_U64(test, tills.cash_count, 1);
    CHECK_EQ_U64(test, tills.card_count, 2);
    CHECK_EQ_U64(test, tills.card[1], 7);
    CHECK_EQ_U64(test, tills.tip_count, 2);
    CHECK_EQ_U64(test, tills.tip_bytes[0], 5);
    CHECK_EQ_U64(test, tills.tip_bytes[1], 4);
    CHECK(test, memcmp(tills.tip, "TIP-1", 5) == 0 && memcmp(tills.tip + 20, "9001", 4) == 0);
    CHECK_EQ_U64(test, tills.tip[5], 0);
}

static void t_the_limits_are_accepted_at_their_edges(ctest_t *test) {
    set_map((const char *const[]){"1,2,3,4,5,6,7,8", "4294967295", "9,10,11,12,13,14,15,16", "1",
            "!!!!!!!!!!!!!!!!!!!!,~,a,9999999999"});
    CHECK(test, accepted());
    CHECK_EQ_U64(test, tills.door_count, 8);
    CHECK_EQ_U64(test, tills.door[7], 8);
    CHECK_EQ_U64(test, tills.bar[0], 4294967295u);
    CHECK_EQ_U64(test, tills.cash_count, 8);
    CHECK_EQ_U64(test, tills.tip_count, 4);
    CHECK_EQ_U64(test, tills.tip_bytes[0], 20);
    CHECK_EQ_U64(test, tills.tip_bytes[1], 1);
    CHECK_EQ_U64(test, tills.tip_bytes[3], 10);
}

static void t_no_key_is_an_unconfigured_map(ctest_t *test) {
    static icash_tills_set zero;
    set_map((const char *const[]){NULL, NULL, NULL, NULL, NULL});
    CHECK(test, accepted());
    CHECK(test, memcmp(&tills, &zero, sizeof zero) == 0);
    set_map((const char *const[]){"", "", "", "", ""});
    CHECK(test, accepted());
    CHECK(test, memcmp(&tills, &zero, sizeof zero) == 0);
}

static void t_a_missing_key_beside_others_is_refused(ctest_t *test) {
    set_map((const char *const[]){NULL, "4", "1", "3", "T"});
    CHECK(test, refused_as(VENUE_PARTIAL, VENUE_KEY_DOOR));
    set_map((const char *const[]){"1", "", "1", "3", "T"});
    CHECK(test, refused_as(VENUE_PARTIAL, VENUE_KEY_BAR));
    set_map((const char *const[]){"1", "4", NULL, "3", "T"});
    CHECK(test, refused_as(VENUE_PARTIAL, VENUE_KEY_CASH));
    set_map((const char *const[]){"1", "4", "1", NULL, "T"});
    CHECK(test, refused_as(VENUE_PARTIAL, VENUE_KEY_CARD));
    set_map((const char *const[]){"1", "4", "1", "3", NULL});
    CHECK(test, refused_as(VENUE_PARTIAL, VENUE_KEY_TIPS));
    set_map((const char *const[]){NULL, NULL, NULL, NULL, "T"});
    CHECK(test, refused_as(VENUE_PARTIAL, VENUE_KEY_DOOR));
}

static void t_an_id_that_is_not_a_plain_number_is_refused(ctest_t *test) {
    const char *bad[] = {"0", "01", "4294967296", "12345678901", "1a", "-1", " 1", "1 ", "+1", "1,,2", "1,", ",1", "9:",
                         "1/", "18446744073709551617"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        set_map((const char *const[]){"1", bad[index], "1", "3", "T"});
        CHECK(test, refused_as(VENUE_NOT_IDS, VENUE_KEY_BAR));
        set_map((const char *const[]){"1", "4", "1", bad[index], "T"});
        CHECK(test, refused_as(VENUE_NOT_IDS, VENUE_KEY_CARD));
    }
}

static void t_a_ninth_or_repeated_id_is_refused(ctest_t *test) {
    set_map((const char *const[]){"1,2,3,4,5,6,7,8,9", "10", "1", "3", "T"});
    CHECK(test, refused_as(VENUE_TOO_MANY, VENUE_KEY_DOOR));
    set_map((const char *const[]){"1", "4", "1,2,3,4,5,6,7,8,x", "9", "T"});
    CHECK(test, refused_as(VENUE_TOO_MANY, VENUE_KEY_CASH));
    set_map((const char *const[]){"1,5,1", "4", "1", "3", "T"});
    CHECK(test, refused_as(VENUE_REPEATED, VENUE_KEY_DOOR));
    set_map((const char *const[]){"1", "4", "1", "3,3", "T"});
    CHECK(test, refused_as(VENUE_REPEATED, VENUE_KEY_CARD));
}

static void t_a_register_or_pay_type_on_both_sides_is_refused(ctest_t *test) {
    set_map((const char *const[]){"1,5", "4,5", "1", "3", "T"});
    CHECK(test, refused_as(VENUE_SHARES_DOOR, VENUE_KEY_BAR));
    set_map((const char *const[]){"1,5", "4", "1,2", "3,2", "T"});
    CHECK(test, refused_as(VENUE_SHARES_CASH, VENUE_KEY_CARD));
    set_map((const char *const[]){"1,5", "4", "4", "5", "T"});
    CHECK(test, accepted());
}

static void t_a_tip_item_outside_the_rules_is_refused(ctest_t *test) {
    const char *bad[] = {"T,", ",T", "T,,U", "123456789012345678901", "T U", "T\x7f", "T\x80", "T\x1f", "\xc3\xa9"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        set_map((const char *const[]){"1", "4", "1", "3", bad[index]});
        CHECK(test, refused_as(VENUE_NOT_TIPS, VENUE_KEY_TIPS));
    }
    set_map((const char *const[]){"1", "4", "1", "3", "A,B,C,D,E"});
    CHECK(test, refused_as(VENUE_TOO_MANY, VENUE_KEY_TIPS));
    set_map((const char *const[]){"1", "4", "1", "3", "A,A"});
    CHECK(test, accepted());
}

static void t_the_door_list_is_checked_before_the_others(ctest_t *test) {
    set_map((const char *const[]){"0", "x", "y", "z", "\x01"});
    CHECK(test, refused_as(VENUE_NOT_IDS, VENUE_KEY_DOOR));
    set_map((const char *const[]){"1", "1", "1", "1", "\x01"});
    CHECK(test, refused_as(VENUE_SHARES_DOOR, VENUE_KEY_BAR));
}

CTEST_SUITE("club_venue_icash",
            {"a_full_map_fills_every_list_in_order", t_a_full_map_fills_every_list_in_order},
            {"the_limits_are_accepted_at_their_edges", t_the_limits_are_accepted_at_their_edges},
            {"no_key_is_an_unconfigured_map", t_no_key_is_an_unconfigured_map},
            {"a_missing_key_beside_others_is_refused", t_a_missing_key_beside_others_is_refused},
            {"an_id_that_is_not_a_plain_number_is_refused", t_an_id_that_is_not_a_plain_number_is_refused},
            {"a_ninth_or_repeated_id_is_refused", t_a_ninth_or_repeated_id_is_refused},
            {"a_register_or_pay_type_on_both_sides_is_refused", t_a_register_or_pay_type_on_both_sides_is_refused},
            {"a_tip_item_outside_the_rules_is_refused", t_a_tip_item_outside_the_rules_is_refused},
            {"the_door_list_is_checked_before_the_others", t_the_door_list_is_checked_before_the_others})
