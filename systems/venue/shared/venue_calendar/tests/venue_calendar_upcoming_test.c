#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_bench.h"

static const venue_calendar_entry *listed[VENUE_CALENDAR_EVENTS_CAP + 1];

typedef struct sample {
    unsigned number;
    int64_t start;
    int64_t end;
    uint8_t brand;
    uint8_t extra;
    uint8_t status;
} sample;

static bool add_sample(const sample *sample_row) {
    calendar_event_set core = calendar_bench_core(sample_row->number, sample_row->start, sample_row->end, sample_row->brand);
    core.extra_brands = sample_row->extra;
    core.status = sample_row->status;
    return bench_set_event(&core);
}

static bool add(unsigned number, int64_t start, int64_t end) {
    return add_sample(&(sample){number, start, end, 1, 0, 1});
}

static bool add_with(unsigned number, int64_t start, uint8_t brand, uint8_t extra) {
    return add_sample(&(sample){number, start, 200, brand, extra, 1});
}

static size_t upcoming(int64_t now, uint8_t brand, size_t cap) {
    venue_calendar_filter filter = {.now_utc = now, .brand = brand};
    return venue_calendar_upcoming(calendar_bench_calendar(), &filter, listed, cap);
}

static void t_orders_by_start_time(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, add(1, 300, 400));
    CHECK(test, add(2, 100, 400));
    CHECK(test, add(3, 200, 400));
    CHECK_EQ_U64(test, upcoming(0, 0, 10), 3);
    CHECK_EQ_U64(test, bench_number_of(listed[0]), 2);
    CHECK_EQ_U64(test, bench_number_of(listed[1]), 3);
    CHECK_EQ_U64(test, bench_number_of(listed[2]), 1);
}

static void t_equal_start_times_order_by_id_bytes(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, add(0x0203, 100, 200));
    CHECK(test, add(0x0105, 100, 200));
    CHECK(test, add(0x0104, 100, 200));
    CHECK(test, add(0x0001, 150, 200));
    CHECK_EQ_U64(test, upcoming(0, 0, 10), 4);
    CHECK_EQ_U64(test, bench_number_of(listed[0]), 0x0104);
    CHECK_EQ_U64(test, bench_number_of(listed[1]), 0x0105);
    CHECK_EQ_U64(test, bench_number_of(listed[2]), 0x0203);
    CHECK_EQ_U64(test, bench_number_of(listed[3]), 0x0001);
}

static void t_end_equal_to_now_is_included(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, add(1, 100, 500));
    CHECK(test, add(2, 100, 499));
    CHECK(test, add(3, 600, 700));
    CHECK_EQ_U64(test, upcoming(500, 0, 10), 2);
    CHECK_EQ_U64(test, bench_number_of(listed[0]), 1);
    CHECK_EQ_U64(test, bench_number_of(listed[1]), 3);
    CHECK_EQ_U64(test, upcoming(501, 0, 10), 1);
}

static void t_only_published_entries_are_listed(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    for (uint8_t status = 0; status <= 4; status++) CHECK(test, add_sample(&(sample){status, 100, 200, 1, 0, status}));
    CHECK_EQ_U64(test, upcoming(0, 0, 10), 1);
    CHECK_EQ_U64(test, bench_number_of(listed[0]), 1);
}

static void t_brand_filter_includes_co_organizers(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, add(1, 100, 200));
    CHECK(test, add_with(2, 110, 2, 0x01));
    CHECK(test, add_with(3, 120, 3, 0x02));
    CHECK(test, add_with(4, 130, 8, 0x80));
    CHECK_EQ_U64(test, upcoming(0, 1, 10), 2);
    CHECK_EQ_U64(test, bench_number_of(listed[0]), 1);
    CHECK_EQ_U64(test, bench_number_of(listed[1]), 2);
    CHECK_EQ_U64(test, upcoming(0, 2, 10), 2);
    CHECK_EQ_U64(test, bench_number_of(listed[1]), 3);
    CHECK_EQ_U64(test, upcoming(0, 8, 10), 1);
    CHECK_EQ_U64(test, upcoming(0, 5, 10), 0);
    CHECK_EQ_U64(test, upcoming(0, 9, 10), 0);
    CHECK_EQ_U64(test, upcoming(0, 0, 10), 4);
}

static void t_cap_keeps_the_earliest(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    for (unsigned number = 0; number < 20; number++) CHECK(test, add(number, (int64_t)(1000 - number * 10), 2000));
    memset(listed, 0, sizeof listed);
    CHECK_EQ_U64(test, upcoming(0, 0, 3), 3);
    CHECK_EQ_U64(test, bench_number_of(listed[0]), 19);
    CHECK_EQ_U64(test, bench_number_of(listed[1]), 18);
    CHECK_EQ_U64(test, bench_number_of(listed[2]), 17);
    CHECK(test, listed[3] == NULL);
    CHECK_EQ_U64(test, upcoming(0, 0, 1), 1);
    CHECK_EQ_U64(test, bench_number_of(listed[0]), 19);
}

static void t_full_calendar_lists_every_entry_in_order(ctest_t *test) {
    bool sorted = true;
    CHECK(test, calendar_bench_open());
    for (unsigned number = 0; number < VENUE_CALENDAR_EVENTS_CAP; number++) {
        CHECK(test, add(number, (int64_t)((number * 7919u) % 1000u), 5000));
    }
    CHECK_EQ_U64(test, upcoming(0, 0, VENUE_CALENDAR_EVENTS_CAP + 1), VENUE_CALENDAR_EVENTS_CAP);
    for (size_t index = 1; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (listed[index - 1]->core.start_utc > listed[index]->core.start_utc) sorted = false;
    }
    CHECK(test, sorted);
}

static void t_empty_calendar_and_null_arguments_list_nothing(ctest_t *test) {
    venue_calendar_filter filter = {0};
    CHECK(test, calendar_bench_open());
    memset(listed, 0, sizeof listed);
    CHECK_EQ_U64(test, upcoming(0, 0, 10), 0);
    CHECK(test, add(1, 100, 200));
    CHECK_EQ_U64(test, venue_calendar_upcoming(NULL, &filter, listed, 10), 0);
    CHECK_EQ_U64(test, venue_calendar_upcoming(calendar_bench_calendar(), NULL, listed, 10), 0);
    CHECK_EQ_U64(test, venue_calendar_upcoming(calendar_bench_calendar(), &filter, NULL, 10), 0);
    CHECK_EQ_U64(test, venue_calendar_upcoming(calendar_bench_calendar(), &filter, listed, 0), 0);
    CHECK(test, listed[0] == NULL);
}

CTEST_SUITE("venue_calendar_upcoming",
            {"orders_by_start_time", t_orders_by_start_time},
            {"equal_start_times_order_by_id_bytes", t_equal_start_times_order_by_id_bytes},
            {"end_equal_to_now_is_included", t_end_equal_to_now_is_included},
            {"only_published_entries_are_listed", t_only_published_entries_are_listed},
            {"brand_filter_includes_co_organizers", t_brand_filter_includes_co_organizers},
            {"cap_keeps_the_earliest", t_cap_keeps_the_earliest},
            {"full_calendar_lists_every_entry_in_order", t_full_calendar_lists_every_entry_in_order},
            {"empty_calendar_and_null_arguments_list_nothing", t_empty_calendar_and_null_arguments_list_nothing})
