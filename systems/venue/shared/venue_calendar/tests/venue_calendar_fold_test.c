#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_bench.h"

static venue_calendar_calendar snapshot;
static venue_calendar_calendar empty;

static void keep_snapshot(void) {
    memcpy(&snapshot, calendar_bench_calendar(), sizeof snapshot);
}

static void t_event_set_stores_the_core(ctest_t *test) {
    calendar_event_set core = calendar_bench_core(7, 1000, 4600, 1);
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_set_event(&core));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 1);
    CHECK(test, venue_calendar_bench_entry(7) != NULL);
    if (venue_calendar_bench_entry(7) == NULL) return;
    CHECK_EQ_MEM(test, &venue_calendar_bench_entry(7)->core, sizeof core, &core, sizeof core);
}

static void t_named_and_slugged_store_the_text(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_text(CALENDAR_EVENT_NAMED, 3, "Invented Night"));
    CHECK(test, calendar_bench_text(CALENDAR_EVENT_SLUGGED, 3, "invented-night"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 1);
    CHECK(test, venue_calendar_bench_entry(3) != NULL);
    if (venue_calendar_bench_entry(3) == NULL) return;
    CHECK_EQ_STR(test, venue_calendar_bench_entry(3)->name, "Invented Night");
    CHECK_EQ_STR(test, venue_calendar_bench_entry(3)->slug, "invented-night");
    CHECK_EQ_U64(test, venue_calendar_bench_entry(3)->core.status, 0);
}

static void t_brand_set_fills_slot_brand_minus_one(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_brand(3, "Third Brand", "https://events.example/e/"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->brands[2].brand, 3);
    CHECK_EQ_STR(test, calendar_bench_calendar()->brands[2].name, "Third Brand");
    CHECK_EQ_STR(test, calendar_bench_calendar()->brands[2].url_base, "https://events.example/e/");
    CHECK_EQ_U64(test, calendar_bench_calendar()->brands[0].brand, 0);
}

static void t_brand_set_out_of_range_is_counted_not_stored(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK_EQ_I64(test, venue_calendar_bench_fold(CALENDAR_BRAND_SET, &(calendar_brand_set){.brand = 9}, sizeof(calendar_brand_set), true),
                 EVTEST_OK);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 1);
    CHECK_EQ_MEM(test, calendar_bench_calendar()->brands, sizeof calendar_bench_calendar()->brands, empty.brands, sizeof empty.brands);
}

static void t_event_removed_clears_the_entry(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(5, 100, 3700));
    CHECK(test, bench_remove_event(6));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 1);
    CHECK(test, bench_remove_event(5));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 0);
    CHECK(test, venue_calendar_bench_entry(5) == NULL);
    CHECK_EQ_MEM(test, calendar_bench_calendar(), sizeof empty, &empty, sizeof empty);
}

static void t_rejected_is_counted(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_rejected(1, CALENDAR_REJECTED_BAD_TIME));
    CHECK(test, calendar_bench_rejected(1, CALENDAR_REJECTED_BAD_TIME));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 2);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 0);
}

static bool fold_round(void) {
    return bench_brand(1, "One", "https://events.example/e/") && calendar_bench_add_event(2, 500, 4100) &&
           calendar_bench_text(CALENDAR_EVENT_NAMED, 2, "Two") && calendar_bench_text(CALENDAR_EVENT_SLUGGED, 2, "two") &&
           bench_remove_event(9);
}

static void t_state_facts_applied_twice_equal_once(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, fold_round());
    keep_snapshot();
    CHECK(test, fold_round());
    CHECK_EQ_MEM(test, calendar_bench_calendar(), sizeof snapshot, &snapshot, sizeof snapshot);
}

static bool fold_in_order(const unsigned *order) {
    for (unsigned index = 0; index < 3; index++) {
        if (order[index] == 0 && !calendar_bench_add_event(4, 900, 4500)) return false;
        if (order[index] == 1 && !calendar_bench_text(CALENDAR_EVENT_NAMED, 4, "Four")) return false;
        if (order[index] == 2 && !calendar_bench_text(CALENDAR_EVENT_SLUGGED, 4, "four")) return false;
    }
    return true;
}

static void t_core_name_slug_order_does_not_matter(ctest_t *test) {
    static const unsigned orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    CHECK(test, calendar_bench_open());
    CHECK(test, fold_in_order(orders[0]));
    keep_snapshot();
    for (unsigned index = 1; index < 6; index++) {
        CHECK(test, calendar_bench_open());
        CHECK(test, fold_in_order(orders[index]));
        CHECK_EQ_MEM(test, calendar_bench_calendar(), sizeof snapshot, &snapshot, sizeof snapshot);
    }
    CHECK_EQ_U64(test, snapshot.n_events, 1);
}

static void t_full_calendar_drops_and_counts_a_new_id(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_fill_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, VENUE_CALENDAR_EVENTS_CAP);
    CHECK(test, calendar_bench_add_event(VENUE_CALENDAR_EVENTS_CAP, 1, 3601));
    CHECK(test, calendar_bench_text(CALENDAR_EVENT_NAMED, VENUE_CALENDAR_EVENTS_CAP, "x"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, VENUE_CALENDAR_EVENTS_CAP);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 2);
    CHECK(test, venue_calendar_bench_entry(VENUE_CALENDAR_EVENTS_CAP) == NULL);
    CHECK(test, calendar_bench_text(CALENDAR_EVENT_NAMED, 0, "known"));
    CHECK_EQ_STR(test, venue_calendar_bench_entry(0)->name, "known");
}

static void t_commands_and_unknown_types_are_ignored(ctest_t *test) {
    calendar_put_event command = {.brand = 1, .start_utc = 10, .end_utc = 20};
    CHECK(test, calendar_bench_open());
    CHECK_EQ_I64(test, venue_calendar_bench_fold(CALENDAR_PUT_EVENT, &command, sizeof command, false), EVTEST_OK);
    CHECK_EQ_I64(test, venue_calendar_bench_fold(0x0999, &command, sizeof command, false), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, venue_calendar_bench_fold(CALENDAR_EVENT_SET, NULL, 0, false), EVTEST_INVALID);
    CHECK_EQ_MEM(test, calendar_bench_calendar(), sizeof empty, &empty, sizeof empty);
}

CTEST_SUITE("venue_calendar_fold",
            {"event_set_stores_the_core", t_event_set_stores_the_core},
            {"named_and_slugged_store_the_text", t_named_and_slugged_store_the_text},
            {"brand_set_fills_slot_brand_minus_one", t_brand_set_fills_slot_brand_minus_one},
            {"brand_set_out_of_range_is_counted_not_stored", t_brand_set_out_of_range_is_counted_not_stored},
            {"event_removed_clears_the_entry", t_event_removed_clears_the_entry},
            {"rejected_is_counted", t_rejected_is_counted},
            {"state_facts_applied_twice_equal_once", t_state_facts_applied_twice_equal_once},
            {"core_name_slug_order_does_not_matter", t_core_name_slug_order_does_not_matter},
            {"full_calendar_drops_and_counts_a_new_id", t_full_calendar_drops_and_counts_a_new_id},
            {"commands_and_unknown_types_are_ignored", t_commands_and_unknown_types_are_ignored})
