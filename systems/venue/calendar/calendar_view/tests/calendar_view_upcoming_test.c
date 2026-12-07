#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { FILLER_START = 1000, FILLER_END = 5000 };

static const char url_base[] = "https://events.example/e/";

static bool setup(void) {
    return vb_open() && vb_brand(1, "Party Hall", url_base) && vb_brand(2, "Quiet Room", "");
}

static bool add_many(unsigned count) {
    for (unsigned index = 0; index < count; index++) {
        venue_calendar_entry *entry = vb_event(index + 1, FILLER_START + (int64_t)index, FILLER_END, "Filler night");
        if (entry == NULL) return false;
        memcpy(entry->slug, "filler", 6);
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static bool count_is(uint8_t limit, uint8_t brand, const char *count) {
    calendar_answered answered = vb_upcoming(limit, brand);
    return vb_shows(&answered) && !vb_is_error() && vb_has(count);
}

static bool shows_json(uint8_t limit, uint8_t brand, const char *json) {
    calendar_answered answered = vb_upcoming(limit, brand);
    return vb_shows(&answered) && !vb_is_error() && vb_text_is(json);
}

static bool in_order(const char *const *parts, size_t count) {
    const char *cursor = calendar_view_vb_text();
    for (size_t index = 0; index < count; index++) {
        const char *found = strstr(cursor, parts[index]);
        if (found == NULL) return false;
        cursor = found + strlen(parts[index]);
    }
    return true;
}

static void t_empty_calendar_gives_zero_events(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    vb_set_now(1796500800);
    CHECK(test, shows_json(20, 0, "{\"now_utc\":\"2026-12-05T20:00:00Z\",\"count\":0,\"events\":[]}"));
}

static void t_default_limit_is_twenty(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, add_many(25));
    CHECK(test, count_is(20, 0, "\"count\":20,"));
    CHECK(test, count_is(20, 1, "\"count\":20,"));
}

static void t_limit_one_returns_the_first_event(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, vb_published(1, 2000, 3000, "Later") && vb_published(2, 1000, 3000, "Earlier"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(1, 0, "\"count\":1,\"events\":[{\"name\":\"Earlier\","));
    CHECK(test, !vb_has("Later"));
}

static void t_limit_fifty_returns_fifty(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, add_many(60));
    CHECK(test, count_is(50, 0, "\"count\":50,"));
}

static void t_fewer_events_than_the_limit(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, add_many(3));
    CHECK(test, count_is(50, 0, "\"count\":3,"));
}

static void t_events_come_in_cal_upcoming_order(ctest_t *test) {
    static const char *const names[] = {"\"name\":\"First\"", "\"name\":\"A\"", "\"name\":\"B\"", "\"name\":\"C\"",
                                        "\"name\":\"Last\""};
    CHECK(test, setup());
    CHECK(test, vb_published(0x0203, 100, 900, "C") && vb_published(0x0105, 100, 900, "B"));
    CHECK(test, vb_published(0x0104, 100, 900, "A"));
    vb_event(7, 50, 900, "First")->core.brand = 2;
    vb_event(8, 400, 900, "Last")->core.brand = 2;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(20, 0, "\"count\":5,"));
    CHECK(test, in_order(names, sizeof names / sizeof names[0]));
}

static void t_past_event_is_excluded_and_one_ending_now_is_included(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, vb_published(1, 100, 499, "Over") && vb_published(2, 100, 500, "Ends now"));
    CHECK(test, vb_published(3, 600, 700, "Ahead"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    vb_set_now(500);
    CHECK(test, count_is(20, 0, "\"count\":2,\"events\":[{\"name\":\"Ends now\","));
    CHECK(test, vb_has(",{\"name\":\"Ahead\",") && !vb_has("Over"));
}

static void t_only_published_events_are_listed(ctest_t *test) {
    CHECK(test, setup());
    vb_event(1, 100, 900, "Draft")->core.status = 0;
    CHECK(test, vb_published(2, 100, 900, "Public"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(20, 0, "\"count\":1,"));
    CHECK(test, vb_has("Public") && !vb_has("Draft"));
}

static void t_brand_filter_ignores_letter_case(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, vb_published(1, 100, 900, "Party one"));
    vb_event(2, 200, 900, "Quiet one")->core.brand = 2;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(20, 1, "\"count\":1,\"events\":[{\"name\":\"Party one\","));
    CHECK(test, count_is(20, 2, "\"count\":1,\"events\":[{\"name\":\"Quiet one\","));
}

static void t_brand_filter_matches_a_co_organizer(ctest_t *test) {
    CHECK(test, setup());
    vb_event(1, 100, 900, "Shared night")->core.extra_brands = 2;
    CHECK(test, vb_published(2, 200, 900, "Party only"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(20, 2, "\"count\":1,\"events\":[{\"name\":\"Shared night\","));
    CHECK(test, vb_has("\"brand\":\"Party Hall\""));
}

static void t_brand_filter_and_limit_work_together(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, add_many(10));
    vb_event(100, 10, 5000, "Quiet one")->core.brand = 2;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(4, 1, "\"count\":4,"));
    CHECK(test, !vb_has("Quiet one"));
}

static void t_every_field_of_an_event_is_reported(ctest_t *test) {
    venue_calendar_entry *entry;
    CHECK(test, setup());
    entry = vb_event(1, 1796500800, 1796522400, "Spring social");
    CHECK(test, entry != NULL);
    entry->core.kind = 2;
    entry->core.flags = 1;
    memcpy(entry->slug, "spring", 6);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    vb_set_now(VB_NOON_DEC_4);
    CHECK(test, shows_json(20, 0,
                           "{\"now_utc\":\"2026-12-04T10:00:00Z\",\"count\":1,\"events\":[{\"name\":\"Spring social\","
                           "\"start_utc\":\"2026-12-05T20:00:00Z\",\"end_utc\":\"2026-12-06T02:00:00Z\","
                           "\"brand\":\"Party Hall\",\"kind\":\"social\",\"sold_out\":true,"
                           "\"url\":\"https://events.example/e/spring\"}]}"));
}

static void t_kind_values_are_none_party_social_education(ctest_t *test) {
    static const char *const words[] = {"\"kind\":\"none\"", "\"kind\":\"party\"", "\"kind\":\"social\"",
                                        "\"kind\":\"education\""};
    CHECK(test, setup());
    for (unsigned kind = 0; kind < 4; kind++) vb_event(kind + 1, 100 + (int64_t)kind, 900, "Kind check")->core.kind = (uint8_t)kind;
    vb_event(5, 104, 900, "Kind check")->core.kind = 200;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(20, 0, "\"count\":5,"));
    CHECK(test, in_order(words, 4));
    CHECK(test, strstr(strstr(calendar_view_vb_text(), words[3]) + 1, "\"kind\":\"none\"") != NULL);
}

static void t_sold_out_is_a_boolean_in_both_states(ctest_t *test) {
    CHECK(test, setup());
    vb_event(1, 100, 900, "Full")->core.flags = 1;
    CHECK(test, vb_published(2, 200, 900, "Open"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(20, 0, "\"name\":\"Full\""));
    CHECK(test, vb_has("\"kind\":\"party\",\"sold_out\":true}"));
    CHECK(test, vb_has("\"kind\":\"party\",\"sold_out\":false}"));
}

static void t_url_is_omitted_without_slug_or_without_url_base(ctest_t *test) {
    CHECK(test, setup());
    memcpy(vb_event(1, 100, 900, "A")->slug, "slug-a", 6);
    CHECK(test, vb_published(2, 200, 900, "B"));
    memcpy(vb_event(3, 300, 900, "C")->slug, "slug-c", 6);
    vb_staged()->events[2].core.brand = 2;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(20, 0, "\"name\":\"A\",\"start_utc\":\"1970-01-01T00:01:40Z\""));
    CHECK(test, vb_has("\"sold_out\":false,\"url\":\"https://events.example/e/slug-a\"}"));
    CHECK(test, vb_has("\"name\":\"B\",\"start_utc\":\"1970-01-01T00:03:20Z\",\"end_utc\":\"1970-01-01T00:15:00Z\","
                       "\"brand\":\"Party Hall\",\"kind\":\"party\",\"sold_out\":false},"));
    CHECK(test, vb_has("\"brand\":\"Quiet Room\",\"kind\":\"party\",\"sold_out\":false}]}"));
}

static void t_event_of_an_unset_brand_has_an_empty_brand_and_no_url(ctest_t *test) {
    CHECK(test, setup());
    memcpy(vb_event(1, 100, 900, "Orphan")->slug, "slug", 4);
    vb_staged()->events[0].core.brand = 5;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, count_is(20, 0, "\"brand\":\"\",\"kind\":\"party\",\"sold_out\":false}]}"));
    CHECK(test, !vb_has("url"));
}

static void t_a_full_url_base_and_slug_fit(ctest_t *test) {
    char base[41];
    char want[128] = "\"url\":\"";
    venue_calendar_entry *entry;
    memset(base, 'b', 40);
    base[40] = '\0';
    CHECK(test, setup());
    CHECK(test, vb_brand(3, "Wide Brand", base));
    entry = vb_event(1, 100, 900, "Wide");
    entry->core.brand = 3;
    memset(entry->slug, 's', sizeof entry->slug);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    memset(want + 7, 'b', 40);
    memset(want + 47, 's', 56);
    memcpy(want + 103, "\"}]}", 5);
    CHECK(test, count_is(20, 0, want));
}

CTEST_SUITE("calendar_view_upcoming",
            {"empty_calendar_gives_zero_events", t_empty_calendar_gives_zero_events},
            {"default_limit_is_twenty", t_default_limit_is_twenty},
            {"limit_one_returns_the_first_event", t_limit_one_returns_the_first_event},
            {"limit_fifty_returns_fifty", t_limit_fifty_returns_fifty},
            {"fewer_events_than_the_limit", t_fewer_events_than_the_limit},
            {"events_come_in_cal_upcoming_order", t_events_come_in_cal_upcoming_order},
            {"past_event_is_excluded_and_one_ending_now_is_included", t_past_event_is_excluded_and_one_ending_now_is_included},
            {"only_published_events_are_listed", t_only_published_events_are_listed},
            {"brand_filter_ignores_letter_case", t_brand_filter_ignores_letter_case},
            {"brand_filter_matches_a_co_organizer", t_brand_filter_matches_a_co_organizer},
            {"brand_filter_and_limit_work_together", t_brand_filter_and_limit_work_together},
            {"every_field_of_an_event_is_reported", t_every_field_of_an_event_is_reported},
            {"kind_values_are_none_party_social_education", t_kind_values_are_none_party_social_education},
            {"sold_out_is_a_boolean_in_both_states", t_sold_out_is_a_boolean_in_both_states},
            {"url_is_omitted_without_slug_or_without_url_base", t_url_is_omitted_without_slug_or_without_url_base},
            {"event_of_an_unset_brand_has_an_empty_brand_and_no_url", t_event_of_an_unset_brand_has_an_empty_brand_and_no_url},
            {"a_full_url_base_and_slug_fit", t_a_full_url_base_and_slug_fit})
