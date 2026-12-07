#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

static bool find_shows(const calendar_answered *answered) {
    return vb_shows_stored(answered) && !vb_is_error();
}

static void t_an_event_of_extreme_times_is_listed_without_overflow(ctest_t *test) {
    calendar_answered answered = vb_find("1970-01-01", "1970-02-01");
    CHECK(test, vb_standard() && vb_published(1, INT64_MIN, INT64_MAX, "X") && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, find_shows(&answered));
    CHECK(test, vb_text_is("1 event on the nights 1970-01-01 to 1970-02-01 (local time).\n"
                           "1970-01-01 02:00-2199-12-31 23:59 X | series: none | status: published | id: "
                           "e1000000-0000-0000-0000-000000000001\n"));
}

static bool extreme_pairs_staged(void) {
    static const int64_t extremes[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX - 1, INT64_MAX};
    const size_t count = sizeof extremes / sizeof extremes[0];
    unsigned number = 0;
    if (!vb_standard() || !vb_series(1, "S")) return false;
    for (size_t first = 0; first < count; first++) {
        for (size_t second = 0; second < count; second++) {
            number++;
            if (!vb_published(number, extremes[first], extremes[second], "E") || !vb_link(number, 1)) return false;
        }
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static bool every_read_shows(void) {
    calendar_answered upcoming = vb_upcoming(50, 0);
    calendar_answered range = vb_find("1970-01-01", "1970-03-03");
    calendar_answered series = vb_list_series();
    return find_shows(&upcoming) && find_shows(&range) && find_shows(&series);
}

static void t_every_pair_of_extreme_times_is_shown_by_every_read(ctest_t *test) {
    CHECK(test, extreme_pairs_staged());
    vb_set_time_us(INT64_MAX);
    CHECK(test, every_read_shows());
    vb_set_time_us(INT64_MIN);
    CHECK(test, every_read_shows());
}

static void t_an_offset_of_the_highest_value_shows_only_the_count(ctest_t *test) {
    calendar_answered answered = vb_date("2026-12-04");
    CHECK(test, vb_standard() && vb_published(1, 1796414400, 1796443200, "E") && calendar_view_vb_publish() == EVTEST_OK);
    answered.offset = INT64_MAX;
    CHECK(test, find_shows(&answered));
    CHECK(test, vb_text_is("1 event on the night of 2026-12-04 (local time); showing from offset 9223372036854775807.\n"));
}

static void t_a_brand_past_the_slots_matches_no_co_organizer_bit(ctest_t *test) {
    calendar_answered answered = vb_date("2026-12-04");
    venue_calendar_entry *entry;
    CHECK(test, vb_standard());
    entry = vb_event(1, 1796414400, 1796443200, "E");
    CHECK(test, entry != NULL);
    entry->core.extra_brands = UINT8_MAX;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    for (uint32_t brand = 9; brand <= UINT8_MAX; brand++) {
        answered.brand = (uint8_t)brand;
        CHECK(test, find_shows(&answered) && vb_has("0 events on the night"));
    }
    for (uint8_t brand = 0; brand <= 8; brand++) {
        answered.brand = brand;
        CHECK(test, find_shows(&answered) && vb_has("1 event on the night"));
    }
}

static void t_a_brand_record_unlike_its_slot_names_no_brand(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 0);
    CHECK(test, vb_standard() && vb_published(1, 100, 900, "E"));
    memcpy(vb_staged()->events[0].slug, "slug", 4);
    vb_staged()->brands[0].brand = 5;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, find_shows(&answered));
    CHECK(test, vb_has("\"brand\":\"\",\"kind\":\"party\",\"sold_out\":false}]}") && !vb_has("url"));
}

static void t_statuses_and_kinds_past_their_range_have_their_default_words(ctest_t *test) {
    calendar_answered find = vb_date("2026-12-04");
    calendar_answered upcoming = vb_upcoming(20, 0);
    venue_calendar_entry *entry;
    CHECK(test, vb_standard());
    entry = vb_event(1, 1796414400, 1796443200, "E");
    CHECK(test, entry != NULL);
    entry->core.status = VENUE_CALENDAR_STATUS_PUBLISHED;
    entry->core.kind = UINT8_MAX;
    entry->core.flags = UINT8_MAX;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && find_shows(&upcoming));
    CHECK(test, vb_has("\"kind\":\"none\",\"sold_out\":true"));
    entry->core.status = UINT8_MAX;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && find_shows(&find) && vb_has("| status: unknown |"));
}

static bool two_events_one_in_a_series(void) {
    return vb_standard() && vb_series(1, "S") && vb_published(1, 1796414400, 1796443200, "In") &&
           vb_published(2, 1796414400, 1796443200, "Out") && vb_link(1, 1) && calendar_view_vb_publish() == EVTEST_OK;
}

static void t_a_zero_series_id_given_matches_the_events_without_a_series(ctest_t *test) {
    calendar_answered answered = vb_date("2026-12-04");
    CHECK(test, two_events_one_in_a_series());
    answered.series_given = 1;
    CHECK(test, find_shows(&answered));
    CHECK(test, vb_has("1 event on the night"));
    CHECK(test, vb_has("Out |") && !vb_has("In |"));
}

static void t_an_event_without_a_core_is_never_found(ctest_t *test) {
    calendar_answered find = vb_date("2026-12-04");
    calendar_answered upcoming = vb_upcoming(20, 0);
    CHECK(test, vb_standard() && vb_published(1, 1796414400, 1796443200, "Named only"));
    vb_staged()->events[0].core.brand = 0;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, find_shows(&find) && vb_has("0 events on the night"));
    CHECK(test, find_shows(&upcoming) && vb_has("\"count\":1,"));
}

CTEST_SUITE("calendar_view_stored",
            {"an_event_of_extreme_times_is_listed_without_overflow", t_an_event_of_extreme_times_is_listed_without_overflow},
            {"every_pair_of_extreme_times_is_shown_by_every_read", t_every_pair_of_extreme_times_is_shown_by_every_read},
            {"an_offset_of_the_highest_value_shows_only_the_count", t_an_offset_of_the_highest_value_shows_only_the_count},
            {"a_brand_past_the_slots_matches_no_co_organizer_bit", t_a_brand_past_the_slots_matches_no_co_organizer_bit},
            {"a_brand_record_unlike_its_slot_names_no_brand", t_a_brand_record_unlike_its_slot_names_no_brand},
            {"statuses_and_kinds_past_their_range_have_their_default_words",
             t_statuses_and_kinds_past_their_range_have_their_default_words},
            {"a_zero_series_id_given_matches_the_events_without_a_series",
             t_a_zero_series_id_given_matches_the_events_without_a_series},
            {"an_event_without_a_core_is_never_found", t_an_event_without_a_core_is_never_found})
