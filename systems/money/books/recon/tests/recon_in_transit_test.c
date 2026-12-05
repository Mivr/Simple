#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    return world_add(&member);
}

static uint8_t transfer(uint32_t match, int64_t amount) {
    books_recon_member_added member = world_reason(match, BOOKS_REASON_OWN_TRANSFER, amount);
    return world_add(&member);
}

static bool outgoing(const char *day, int64_t cents, uint32_t line) {
    return world_line(WORLD_WALLET, day, cents) == line && add(0, BOOKS_MEMBER_LINE, line, cents) == WORLD_ACCEPTED &&
           transfer(line, -cents) == WORLD_ACCEPTED;
}

static void t_a_lone_transfer_is_in_transit(ctest_t *test) {
    world_setup();
    CHECK(test, outgoing("2026-10-05", -70000, 1));
    CHECK(test, recon_match_in_transit(world_book(), 1));
    CHECK(test, world_transit_agrees());
}

static void t_an_opposite_transfer_closes_it(ctest_t *test) {
    world_setup();
    CHECK(test, outgoing("2026-10-05", -70000, 1));
    CHECK(test, outgoing("2026-10-06", 70000, 2));
    CHECK(test, !recon_match_in_transit(world_book(), 1));
    CHECK(test, !recon_match_in_transit(world_book(), 2));
    CHECK(test, world_transit_agrees());
}

static void t_pairing_closes_the_earlier_match_first(ctest_t *test) {
    world_setup();
    CHECK(test, outgoing("2026-10-05", -70000, 1));
    CHECK(test, outgoing("2026-10-06", -70000, 2));
    CHECK(test, outgoing("2026-10-07", 70000, 3));
    CHECK(test, !recon_match_in_transit(world_book(), 1));
    CHECK(test, recon_match_in_transit(world_book(), 2));
    CHECK(test, !recon_match_in_transit(world_book(), 3));
    CHECK(test, world_transit_agrees());
}

static void t_the_opposite_in_the_next_month_still_pairs(ctest_t *test) {
    world_setup();
    CHECK(test, outgoing("2026-10-30", -70000, 1));
    CHECK(test, outgoing("2026-11-02", 70000, 2));
    CHECK(test, !recon_match_in_transit(world_book(), 1));
    CHECK(test, world_transit_agrees());
}

static void t_an_opposite_two_months_away_does_not_pair(ctest_t *test) {
    world_setup();
    CHECK(test, outgoing("2026-10-05", -70000, 1));
    CHECK(test, world_line(WORLD_MAIN, "2026-12-02", 70000) == 2);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, 70000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, transfer(2, -70000), WORLD_ACCEPTED);
    CHECK(test, recon_match_in_transit(world_book(), 1));
    CHECK(test, world_transit_agrees());
}

static void t_a_dissolved_or_unknown_match_is_not_in_transit(ctest_t *test) {
    world_setup();
    CHECK(test, outgoing("2026-10-05", -70000, 1));
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong"), WORLD_ACCEPTED);
    CHECK(test, !recon_match_in_transit(world_book(), 1));
    CHECK(test, !recon_match_in_transit(world_book(), 9));
    CHECK(test, world_transit_agrees());
}

static void t_many_matches_of_one_month_still_agree_with_the_report(ctest_t *test) {
    world_setup();
    for (uint32_t place = 1; place <= 40u; place++) CHECK(test, outgoing("2026-10-05", -100 - (int64_t)place, place));
    CHECK(test, recon_match_in_transit(world_book(), 40));
    CHECK(test, world_transit_agrees());
}

CTEST_SUITE("recon_in_transit",
    {"a_lone_transfer_is_in_transit", t_a_lone_transfer_is_in_transit},
    {"an_opposite_transfer_closes_it", t_an_opposite_transfer_closes_it},
    {"pairing_closes_the_earlier_match_first", t_pairing_closes_the_earlier_match_first},
    {"the_opposite_in_the_next_month_still_pairs", t_the_opposite_in_the_next_month_still_pairs},
    {"an_opposite_two_months_away_does_not_pair", t_an_opposite_two_months_away_does_not_pair},
    {"a_dissolved_or_unknown_match_is_not_in_transit", t_a_dissolved_or_unknown_match_is_not_in_transit},
    {"match_in_transit_agrees_with_the_month_report", t_many_matches_of_one_month_still_agree_with_the_report})
