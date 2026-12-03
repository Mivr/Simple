#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static money_venue_calendar snapshot;
static money_venue_calendar empty;

static void keep_snapshot(void) {
    memcpy(&snapshot, &money_venue_bench_state()->calendar, sizeof snapshot);
}

static void t_event_set_stores_the_core(ctest_t *test) {
    calendar_event_set core = money_venue_bench_core(7, 1000, 4600, 1);
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_event_set(&core));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 1);
    CHECK(test, money_venue_bench_entry(7) != NULL);
    if (money_venue_bench_entry(7) == NULL) return;
    CHECK_EQ_MEM(test, &money_venue_bench_entry(7)->core, sizeof core, &core, sizeof core);
}

static void t_event_named_and_slugged_store_the_text(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 3, "Invented Night"));
    CHECK(test, money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, 3, "invented-night"));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 1);
    CHECK(test, money_venue_bench_entry(3) != NULL);
    if (money_venue_bench_entry(3) == NULL) return;
    CHECK_EQ_STR(test, money_venue_bench_entry(3)->name, "Invented Night");
    CHECK_EQ_STR(test, money_venue_bench_entry(3)->slug, "invented-night");
    CHECK_EQ_U64(test, money_venue_bench_entry(3)->core.status, 0);
}

static void t_event_removed_clears_the_entry(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_event(5, 100, 3700));
    CHECK(test, money_venue_bench_remove_event(6));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 1);
    CHECK(test, money_venue_bench_remove_event(5));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 0);
    CHECK(test, money_venue_bench_entry(5) == NULL);
    CHECK_EQ_MEM(test, &money_venue_bench_state()->calendar, sizeof empty, &empty, sizeof empty);
}

static void t_event_series_set_links_the_event_to_its_series(ctest_t *test) {
    uint8_t series[MONEY_VENUE_ID_BYTES];
    uint8_t expected[MONEY_VENUE_ID_BYTES];
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_event(1, 100, 3700));
    CHECK(test, money_venue_bench_link(1, 3));
    money_venue_bench_id(identity, 1);
    money_venue_bench_series_id(expected, 3);
    CHECK(test, money_venue_event_series(money_venue_bench_state(), identity, series));
    CHECK_EQ_MEM(test, series, sizeof series, expected, sizeof expected);
    CHECK(test, money_venue_bench_link(1, 0));
    CHECK(test, !money_venue_event_series(money_venue_bench_state(), identity, series));
}

static void t_event_series_set_makes_a_draft_entry_when_the_event_is_new(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_link(4, 3));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 1);
    CHECK(test, money_venue_bench_entry(4) != NULL);
    CHECK_EQ_U64(test, money_venue_bench_entry(4)->core.brand, 0);
}

static bool fold_round(void) {
    return money_venue_bench_event(2, 500, 4100) &&
           money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 2, "Two") &&
           money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, 2, "two") && money_venue_bench_link(2, 5) &&
           money_venue_bench_remove_event(9);
}

static void t_state_facts_applied_twice_equal_once(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, fold_round());
    keep_snapshot();
    CHECK(test, fold_round());
    CHECK_EQ_MEM(test, &money_venue_bench_state()->calendar, sizeof snapshot, &snapshot, sizeof snapshot);
}

static bool fold_in_order(const unsigned *order) {
    for (unsigned index = 0; index < 3; index++) {
        if (order[index] == 0 && !money_venue_bench_event(4, 900, 4500)) return false;
        if (order[index] == 1 && !money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 4, "Four")) return false;
        if (order[index] == 2 && !money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, 4, "four")) return false;
    }
    return true;
}

static void t_core_name_slug_order_does_not_matter(ctest_t *test) {
    static const unsigned orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    CHECK(test, money_venue_bench_open());
    CHECK(test, fold_in_order(orders[0]));
    keep_snapshot();
    for (unsigned index = 1; index < 6; index++) {
        CHECK(test, money_venue_bench_open());
        CHECK(test, fold_in_order(orders[index]));
        CHECK_EQ_MEM(test, &money_venue_bench_state()->calendar, sizeof snapshot, &snapshot, sizeof snapshot);
    }
    CHECK_EQ_U64(test, snapshot.n_events, 1);
}

static void t_full_calendar_drops_and_counts_a_new_id(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_fill_events(MONEY_VENUE_EVENTS_CAP));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, MONEY_VENUE_EVENTS_CAP);
    CHECK(test, money_venue_bench_event(MONEY_VENUE_EVENTS_CAP, 1, 3601));
    CHECK(test, money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, MONEY_VENUE_EVENTS_CAP, "x"));
    CHECK(test, money_venue_bench_link(MONEY_VENUE_EVENTS_CAP, 3));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, MONEY_VENUE_EVENTS_CAP);
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_rejected, 3);
    CHECK(test, money_venue_bench_entry(MONEY_VENUE_EVENTS_CAP) == NULL);
    CHECK(test, money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 0, "known"));
    CHECK_EQ_STR(test, money_venue_bench_entry(0)->name, "known");
}

static void t_kinds_the_module_does_not_fold_change_nothing(ctest_t *test) {
    calendar_put_event command = {.brand = 1, .start_utc = 10, .end_utc = 20};
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_fold(0x0999, &command, sizeof command, false), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, money_venue_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SET, NULL, 0, false), EVTEST_INVALID);
    CHECK_EQ_MEM(test, &money_venue_bench_state()->calendar, sizeof empty, &empty, sizeof empty);
}

CTEST_SUITE("money_venue_calendar_fold",
            {"event_set_stores_the_core", t_event_set_stores_the_core},
            {"event_named_and_slugged_store_the_text", t_event_named_and_slugged_store_the_text},
            {"event_removed_clears_the_entry", t_event_removed_clears_the_entry},
            {"event_series_set_links_the_event_to_its_series", t_event_series_set_links_the_event_to_its_series},
            {"event_series_set_makes_a_draft_entry_when_the_event_is_new",
             t_event_series_set_makes_a_draft_entry_when_the_event_is_new},
            {"state_facts_applied_twice_equal_once", t_state_facts_applied_twice_equal_once},
            {"core_name_slug_order_does_not_matter", t_core_name_slug_order_does_not_matter},
            {"full_calendar_drops_and_counts_a_new_id", t_full_calendar_drops_and_counts_a_new_id},
            {"kinds_the_module_does_not_fold_change_nothing", t_kinds_the_module_does_not_fold_change_nothing})
