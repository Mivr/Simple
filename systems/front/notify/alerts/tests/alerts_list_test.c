#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { WINTER_DAY = 20468, SUMMER_DAY = 20649, IDS = 8, NOT_SET = 99 };

static uint32_t ids[IDS];

static bool open_at(uint32_t number, int64_t raised_s) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, number);
    return alerts_bench_fold_opened(&spec, raised_s * 1000000LL) == EVTEST_OK;
}

static bool open_five(void) {
    bench_mark two = {.notification = 2, .person = BENCH_PERSON};
    bench_mark four = {.notification = 4, .person = BENCH_PERSON};
    if (!alerts_bench_open() || !alerts_bench_fill(5)) return false;
    return alerts_bench_fold_done(&two, 1000000) == EVTEST_OK && alerts_bench_fold_done(&four, 1000000) == EVTEST_OK;
}

static alerts_filter filter(uint8_t show, int32_t from_day, int32_t to_day) {
    return (alerts_filter){.from_day = from_day, .to_day = to_day, .show = show};
}

typedef struct window {
    size_t cap;
    size_t skip;
} window;

typedef struct outcome {
    const uint32_t *ids;
    size_t count;
    size_t total;
} outcome;

static bool listed(const alerts_filter *wanted, window shown, const outcome *want) {
    alerts_page page = {.ids = ids, .cap = shown.cap, .skip = shown.skip};
    memset(ids, 0, sizeof ids);
    if (!alerts_list_page(alerts_bench_list(), wanted, &page)) return false;
    if (page.written != want->count || page.matched != want->total) return false;
    return memcmp(ids, want->ids, want->count * sizeof want->ids[0]) == 0;
}

static void t_each_show_value_selects_its_states_newest_first(ctest_t *test) {
    alerts_filter open = filter(NOTIFY_SHOW_OPEN, 0, INT32_MAX);
    alerts_filter done = filter(NOTIFY_SHOW_DONE, 0, INT32_MAX);
    alerts_filter all = filter(NOTIFY_SHOW_ALL, 0, INT32_MAX);
    CHECK(test, open_five());
    CHECK(test, listed(&open, (window){.cap = IDS}, &(outcome){(const uint32_t[]){5, 3, 1}, 3, 3}));
    CHECK(test, listed(&done, (window){.cap = IDS}, &(outcome){(const uint32_t[]){4, 2}, 2, 2}));
    CHECK(test, listed(&all, (window){.cap = IDS}, &(outcome){(const uint32_t[]){5, 4, 3, 2, 1}, 5, 5}));
}

static void t_skip_and_cap_page_through_the_matches(ctest_t *test) {
    alerts_filter all = filter(NOTIFY_SHOW_ALL, 0, INT32_MAX);
    alerts_page count_only = {.ids = NULL, .cap = 0};
    alerts_page one = {.ids = ids, .cap = 1};
    CHECK(test, open_five());
    CHECK(test, listed(&all, (window){.cap = 2, .skip = 1}, &(outcome){(const uint32_t[]){4, 3}, 2, 5}));
    CHECK(test, listed(&all, (window){.cap = IDS, .skip = 4}, &(outcome){(const uint32_t[]){1}, 1, 5}));
    CHECK(test, listed(&all, (window){.cap = IDS, .skip = 5}, &(outcome){(const uint32_t[]){0}, 0, 5}));
    CHECK(test, alerts_list_page(alerts_bench_list(), &all, &count_only));
    CHECK_EQ_U64(test, count_only.written, 0);
    CHECK_EQ_U64(test, count_only.matched, 5);
    CHECK(test, alerts_list_page(alerts_bench_list(), &all, &one));
    CHECK_EQ_U64(test, one.written, 1);
    CHECK_EQ_U64(test, ids[0], 5);
}

static bool open_around(int32_t day) {
    int64_t midnight = eutime_local_to_utc(day, 0, ALERTS_UTC_OFFSET_S);
    uint32_t before = alerts_count(alerts_bench_list());
    return open_at(before + 1u, midnight - 1) && open_at(before + 2u, midnight);
}

static void t_date_bounds_follow_local_midnight_in_winter_and_summer(ctest_t *test) {
    alerts_filter inside = filter(NOTIFY_SHOW_ALL, WINTER_DAY, SUMMER_DAY - 1);
    alerts_filter first_day = filter(NOTIFY_SHOW_OPEN, WINTER_DAY - 1, WINTER_DAY - 1);
    alerts_filter last_day = filter(NOTIFY_SHOW_OPEN, SUMMER_DAY, SUMMER_DAY);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, eutime_local_to_utc(WINTER_DAY, 0, ALERTS_UTC_OFFSET_S), (int64_t)WINTER_DAY * 86400 - 7200);
    CHECK_EQ_I64(test, eutime_local_to_utc(SUMMER_DAY, 0, ALERTS_UTC_OFFSET_S), (int64_t)SUMMER_DAY * 86400 - 10800);
    CHECK(test, open_around(WINTER_DAY));
    CHECK(test, open_around(SUMMER_DAY));
    CHECK(test, listed(&inside, (window){.cap = IDS}, &(outcome){(const uint32_t[]){3, 2}, 2, 2}));
    CHECK(test, listed(&first_day, (window){.cap = IDS}, &(outcome){(const uint32_t[]){1}, 1, 1}));
    CHECK(test, listed(&last_day, (window){.cap = IDS}, &(outcome){(const uint32_t[]){4}, 1, 1}));
}

static bool refused(const alerts_list *list, const alerts_filter *wanted, uint32_t *out, size_t cap) {
    alerts_page page = {.ids = out, .cap = cap, .matched = NOT_SET, .written = NOT_SET};
    return !alerts_list_page(list, wanted, &page) && page.matched == 0u && page.written == 0u;
}

static void t_bad_list_inputs_give_nothing(ctest_t *test) {
    alerts_filter good = filter(NOTIFY_SHOW_ALL, 0, INT32_MAX);
    alerts_filter bad = good;
    CHECK(test, open_five());
    CHECK(test, refused(NULL, &good, ids, IDS));
    CHECK(test, refused(alerts_bench_list(), NULL, ids, IDS));
    CHECK(test, refused(alerts_bench_list(), &good, NULL, 1));
    CHECK(test, !alerts_list_page(alerts_bench_list(), &good, NULL));
    bad.show = NOTIFY_SHOW_NONE;
    CHECK(test, refused(alerts_bench_list(), &bad, ids, IDS));
    bad.show = NOTIFY_SHOW_ALL + 1;
    CHECK(test, refused(alerts_bench_list(), &bad, ids, IDS));
    bad = filter(NOTIFY_SHOW_ALL, WINTER_DAY, WINTER_DAY - 1);
    CHECK(test, refused(alerts_bench_list(), &bad, ids, IDS));
}

static void t_each_reserved_byte_of_a_filter_must_be_zero(ctest_t *test) {
    alerts_filter good = filter(NOTIFY_SHOW_ALL, 0, INT32_MAX);
    alerts_filter bad;
    CHECK(test, open_five());
    for (uint32_t place = 0; place < sizeof good.reserved; place++) {
        bad = good;
        bad.reserved[place] = 1;
        CHECK(test, refused(alerts_bench_list(), &bad, ids, IDS));
    }
}

static void t_record_selectors_refuse_bad_input(ctest_t *test) {
    CHECK(test, open_five());
    CHECK(test, alerts_get(NULL, 1) == NULL);
    CHECK(test, alerts_get(alerts_bench_list(), 0) == NULL);
    CHECK(test, alerts_get(alerts_bench_list(), 6) == NULL);
    CHECK(test, alerts_get(alerts_bench_list(), 5) != NULL);
    CHECK_EQ_U64(test, alerts_title(NULL).len, 0);
    CHECK_EQ_U64(test, alerts_count(NULL), 0);
    CHECK_EQ_U64(test, alerts_open_count(NULL), 0);
    CHECK_EQ_U64(test, alerts_free(NULL), 0);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 5);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 3);
    CHECK_EQ_U64(test, alerts_free(alerts_bench_list()), NOTIFY_CAP - 5);
}

static void t_a_title_of_32_bytes_has_no_zero(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, 1);
    spec.title = "abcdefghijklmnopqrstuvwxyz012345";
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_title(alerts_get(alerts_bench_list(), 1)).len, NOTIFY_TITLE_MAX);
    CHECK_EQ_MEM(test, alerts_title(alerts_get(alerts_bench_list(), 1)).ptr, NOTIFY_TITLE_MAX, spec.title, NOTIFY_TITLE_MAX);
}

static void t_note_selectors_refuse_bad_input(ctest_t *test) {
    bench_mark one = {.notification = 1, .person = BENCH_PERSON, .note = "fixed"};
    bench_mark three = {.notification = 3, .person = BENCH_PERSON, .note = "fixed"};
    CHECK(test, open_five());
    CHECK_EQ_I64(test, alerts_bench_fold_done(&one, 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&three, 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_note(NULL, 3).len, 0);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 0).len, 0);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), NOTIFY_CAP + 1).len, 0);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 2).len, 0);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 5).len, 0);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 3).len, 5);
    CHECK_EQ_U64(test, alerts_note_room(NULL), 0);
    CHECK_EQ_U64(test, alerts_note_room(alerts_bench_list()), ALERTS_NOTE_POOL - 10);
}

CTEST_SUITE("alerts_list",
            {"each_show_value_selects_its_states_newest_first", t_each_show_value_selects_its_states_newest_first},
            {"skip_and_cap_page_through_the_matches", t_skip_and_cap_page_through_the_matches},
            {"date_bounds_follow_local_midnight_in_winter_and_summer",
             t_date_bounds_follow_local_midnight_in_winter_and_summer},
            {"bad_list_inputs_give_nothing", t_bad_list_inputs_give_nothing},
            {"each_reserved_byte_of_a_filter_must_be_zero", t_each_reserved_byte_of_a_filter_must_be_zero},
            {"record_selectors_refuse_bad_input", t_record_selectors_refuse_bad_input},
            {"a_title_of_32_bytes_has_no_zero", t_a_title_of_32_bytes_has_no_zero},
            {"note_selectors_refuse_bad_input", t_note_selectors_refuse_bad_input})
