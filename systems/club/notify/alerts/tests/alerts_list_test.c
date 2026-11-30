#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum { WINTER_DAY = 20468, SUMMER_DAY = 20649, IDS = 8, NOT_SET = 99 };

static nfx_store_t g_store;
static uint32_t g_ids[IDS];

static uint32_t open_at(uint32_t number, int64_t raised_utc) {
    notify_raise_t raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, number);
    raise.raised_utc = (uint32_t)raised_utc;
    if (nfx_send(&g_store, NOTIFY_RAISE, &raise, sizeof raise) != NFX_ACCEPTED) return 0;
    return g_store.records.n_records;
}

static notify_filter_t filter(uint8_t show, int32_t from_day, int32_t to_day) {
    notify_filter_t made;
    memset(&made, 0, sizeof made);
    made.show = show;
    made.from_day = from_day;
    made.to_day = to_day;
    return made;
}

static bool listed(const notify_filter_t *wanted, size_t skip, size_t cap, const uint32_t *expected,
                   size_t count, size_t all) {
    size_t matched = NOT_SET;
    size_t written;
    memset(g_ids, 0, sizeof g_ids);
    written = notify_list(&g_store.records, wanted, skip, g_ids, cap, &matched);
    return written == count && matched == all && memcmp(g_ids, expected, count * sizeof expected[0]) == 0;
}

static bool open_five(void) {
    uint32_t number;
    nfx_reset(&g_store);
    for (number = 1; number <= 5; number++) {
        if (nfx_open(&g_store, NOTIFY_KIND_INVOICE_UNPAID, number) != number) return false;
    }
    return nfx_mark(&g_store, 2, 0) == NFX_ACCEPTED && nfx_mark(&g_store, 4, 0) == NFX_ACCEPTED;
}

static void t_each_show_value_selects_its_states_newest_first(ctest_t *t) {
    notify_filter_t open = filter(NOTIFY_SHOW_OPEN, 0, INT32_MAX);
    notify_filter_t done = filter(NOTIFY_SHOW_DONE, 0, INT32_MAX);
    notify_filter_t all = filter(NOTIFY_SHOW_ALL, 0, INT32_MAX);
    CHECK(t, open_five());
    CHECK(t, listed(&open, 0, IDS, (const uint32_t[]){5, 3, 1}, 3, 3));
    CHECK(t, listed(&done, 0, IDS, (const uint32_t[]){4, 2}, 2, 2));
    CHECK(t, listed(&all, 0, IDS, (const uint32_t[]){5, 4, 3, 2, 1}, 5, 5));
}

static void t_skip_and_cap_page_through_the_matches(ctest_t *t) {
    notify_filter_t all = filter(NOTIFY_SHOW_ALL, 0, INT32_MAX);
    size_t matched = NOT_SET;
    CHECK(t, open_five());
    CHECK(t, listed(&all, 1, 2, (const uint32_t[]){4, 3}, 2, 5));
    CHECK(t, listed(&all, 4, IDS, (const uint32_t[]){1}, 1, 5));
    CHECK(t, listed(&all, 5, IDS, (const uint32_t[]){0}, 0, 5));
    CHECK_EQ_U64(t, notify_list(&g_store.records, &all, 0, NULL, 0, &matched), 0);
    CHECK_EQ_U64(t, matched, 5);
    CHECK_EQ_U64(t, notify_list(&g_store.records, &all, 0, g_ids, 1, NULL), 1);
    CHECK_EQ_U64(t, g_ids[0], 5);
}

static bool open_around(int32_t day) {
    int64_t midnight = eutime_local_to_utc(day, 0, CLUB_UTC_OFFSET_S);
    uint32_t before = g_store.records.n_records;
    return open_at(before + 1u, midnight - 1) == before + 1u && open_at(before + 2u, midnight) == before + 2u;
}

static void t_date_bounds_follow_local_midnight_in_winter_and_summer(ctest_t *t) {
    notify_filter_t inside = filter(NOTIFY_SHOW_ALL, WINTER_DAY, SUMMER_DAY - 1);
    notify_filter_t first_day = filter(NOTIFY_SHOW_OPEN, WINTER_DAY - 1, WINTER_DAY - 1);
    notify_filter_t last_day = filter(NOTIFY_SHOW_OPEN, SUMMER_DAY, SUMMER_DAY);
    nfx_reset(&g_store);
    CHECK_EQ_I64(t, eutime_local_to_utc(WINTER_DAY, 0, CLUB_UTC_OFFSET_S), (int64_t)WINTER_DAY * 86400 - 7200);
    CHECK_EQ_I64(t, eutime_local_to_utc(SUMMER_DAY, 0, CLUB_UTC_OFFSET_S), (int64_t)SUMMER_DAY * 86400 - 10800);
    CHECK(t, open_around(WINTER_DAY));
    CHECK(t, open_around(SUMMER_DAY));
    CHECK(t, listed(&inside, 0, IDS, (const uint32_t[]){3, 2}, 2, 2));
    CHECK(t, listed(&first_day, 0, IDS, (const uint32_t[]){1}, 1, 1));
    CHECK(t, listed(&last_day, 0, IDS, (const uint32_t[]){4}, 1, 1));
}

static bool refused(const notify_slice_t *slice, const notify_filter_t *wanted, uint32_t *out, size_t cap) {
    size_t matched = NOT_SET;
    return notify_list(slice, wanted, 0, out, cap, &matched) == 0 && matched == 0;
}

static void t_bad_list_inputs_give_nothing(ctest_t *t) {
    notify_filter_t good = filter(NOTIFY_SHOW_ALL, 0, INT32_MAX);
    notify_filter_t bad = good;
    size_t position;
    CHECK(t, open_five());
    CHECK(t, refused(NULL, &good, g_ids, IDS));
    CHECK(t, refused(&g_store.records, NULL, g_ids, IDS));
    CHECK(t, refused(&g_store.records, &good, NULL, 1));
    bad.show = 0;
    CHECK(t, refused(&g_store.records, &bad, g_ids, IDS));
    bad.show = NOTIFY_SHOW_ALL + 1;
    CHECK(t, refused(&g_store.records, &bad, g_ids, IDS));
    bad = filter(NOTIFY_SHOW_ALL, WINTER_DAY, WINTER_DAY - 1);
    CHECK(t, refused(&g_store.records, &bad, g_ids, IDS));
    for (position = 0; position < sizeof good.reserved; position++) {
        bad = good;
        bad.reserved[position] = 1;
        CHECK(t, refused(&g_store.records, &bad, g_ids, IDS));
    }
}

static void t_record_selectors_refuse_bad_input(ctest_t *t) {
    CHECK(t, open_five());
    CHECK(t, notify_get(NULL, 1) == NULL);
    CHECK(t, notify_get(&g_store.records, 0) == NULL);
    CHECK(t, notify_get(&g_store.records, 6) == NULL);
    CHECK(t, notify_get(&g_store.records, 5) != NULL);
    CHECK_EQ_U64(t, notify_title(NULL).len, 0);
    CHECK_EQ_U64(t, notify_count(NULL), 0);
    CHECK_EQ_U64(t, notify_open_count(NULL), 0);
    CHECK_EQ_U64(t, notify_free(NULL), 0);
    CHECK_EQ_U64(t, notify_count(&g_store.records), 5);
    CHECK_EQ_U64(t, notify_open_count(&g_store.records), 3);
    CHECK_EQ_U64(t, notify_free(&g_store.records), NOTIFY_CAP - 5);
}

static void t_a_title_of_32_bytes_has_no_zero(ctest_t *t) {
    notify_record_t record;
    memset(&record, 0, sizeof record);
    memcpy(record.title, "abcdefghijklmnopqrstuvwxyz012345", NOTIFY_TITLE_BYTES);
    CHECK_EQ_U64(t, notify_title(&record).len, NOTIFY_TITLE_BYTES);
    record.title[3] = 0;
    CHECK(t, nfx_str_is(notify_title(&record), "abc"));
}

static void t_note_selectors_refuse_bad_input(ctest_t *t) {
    CHECK(t, open_five());
    CHECK_EQ_U64(t, nfx_mark(&g_store, 1, 5), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_mark(&g_store, 3, 5), NFX_ACCEPTED);
    CHECK(t, nfx_put(&g_store, 3, "fixed", 0) == NFX_ACCEPTED);
    CHECK_EQ_U64(t, notify_note(NULL, 3).len, 0);
    CHECK_EQ_U64(t, notify_note(&g_store.notes, 0).len, 0);
    CHECK_EQ_U64(t, notify_note(&g_store.notes, NOTIFY_CAP + 1).len, 0);
    CHECK_EQ_U64(t, notify_note(&g_store.notes, 2).len, 0);
    CHECK_EQ_U64(t, notify_note(&g_store.notes, 1).len, 0);
    CHECK(t, nfx_str_is(notify_note(&g_store.notes, 3), "fixed"));
    CHECK(t, !notify_note_complete(NULL, 3));
    CHECK(t, !notify_note_complete(&g_store.notes, 0));
    CHECK(t, !notify_note_complete(&g_store.notes, 1));
    CHECK(t, !notify_note_complete(&g_store.notes, 2));
    CHECK(t, notify_note_complete(&g_store.notes, 3));
    CHECK_EQ_U64(t, notify_note_room(NULL), 0);
    CHECK_EQ_U64(t, notify_note_room(&g_store.notes), NOTIFY_NOTE_POOL - 10);
}

CTEST_SUITE("alerts_list",
    {"each_show_value_selects_its_states_newest_first", t_each_show_value_selects_its_states_newest_first},
    {"skip_and_cap_page_through_the_matches", t_skip_and_cap_page_through_the_matches},
    {"date_bounds_follow_local_midnight_in_winter_and_summer",
     t_date_bounds_follow_local_midnight_in_winter_and_summer},
    {"bad_list_inputs_give_nothing", t_bad_list_inputs_give_nothing},
    {"record_selectors_refuse_bad_input", t_record_selectors_refuse_bad_input},
    {"a_title_of_32_bytes_has_no_zero", t_a_title_of_32_bytes_has_no_zero},
    {"note_selectors_refuse_bad_input", t_note_selectors_refuse_bad_input})
