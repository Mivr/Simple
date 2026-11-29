#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);
void csx_series_id(uint8_t *id, unsigned n);
cal_series_t csx_series(unsigned n, const char *name);
cal_event_series_t csx_event_series(unsigned event, unsigned series);
void csx_fold(cal_slice_t *s, uint16_t type, const void *payload, size_t n);

static cal_slice_t g_s;
static const cal_series_t *g_list[CAL_SERIES_CAP];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
    memset(g_list, 0, sizeof g_list);
}

static void set_series(unsigned n, const char *name) {
    cal_series_t x = csx_series(n, name);
    csx_fold(&g_s, CAL_SERIES_SET, &x, sizeof x);
}

static void add_in_series(unsigned event, unsigned series, uint8_t status, int64_t end) {
    cal_event_core_t c = cfx_core(event, 100, end, 1);
    cal_event_series_t x = csx_event_series(event, series);
    c.status = status;
    cfx_set_event(&g_s, &c);
    csx_fold(&g_s, CAL_EVENT_SERIES_SET, &x, sizeof x);
}

static void t_series_returns_the_record_of_a_known_id(ctest_t *t) {
    uint8_t id[16];
    reset();
    set_series(7, "Invented Monthly");
    csx_series_id(id, 7);
    CHECK(t, cal_series(&g_s, id) == &g_s.series[0]);
    csx_series_id(id, 8);
    CHECK(t, cal_series(&g_s, id) == NULL);
    csx_series_id(id, 0);
    CHECK(t, cal_series(&g_s, id) == NULL);
    CHECK(t, cal_series(NULL, id) == NULL);
    CHECK(t, cal_series(&g_s, NULL) == NULL);
}

static void t_series_name_stops_at_the_first_nul(ctest_t *t) {
    uint8_t id[16];
    core_str_t name;
    reset();
    set_series(7, "Invented Monthly");
    csx_series_id(id, 7);
    name = cal_series_name(&g_s, id);
    CHECK_EQ_U64(t, name.len, 16);
    CHECK_EQ_MEM(t, name.ptr, name.len, "Invented Monthly", 16);
}

static void t_an_empty_name_is_still_a_known_series(ctest_t *t) {
    uint8_t id[16];
    core_str_t name;
    reset();
    set_series(7, "");
    csx_series_id(id, 7);
    name = cal_series_name(&g_s, id);
    CHECK(t, name.ptr != NULL);
    CHECK_EQ_U64(t, name.len, 0);
    CHECK(t, cal_series(&g_s, id) != NULL);
}

static void t_a_full_name_has_no_terminator(ctest_t *t) {
    uint8_t id[16];
    cal_series_t x = csx_series(7, "");
    reset();
    memset(x.name, 'q', sizeof x.name);
    csx_fold(&g_s, CAL_SERIES_SET, &x, sizeof x);
    csx_series_id(id, 7);
    CHECK_EQ_U64(t, cal_series_name(&g_s, id).len, CAL_TEXT);
}

static void t_unknown_zero_or_null_series_has_no_name(ctest_t *t) {
    uint8_t id[16];
    reset();
    set_series(7, "Invented Monthly");
    csx_series_id(id, 8);
    CHECK(t, cal_series_name(&g_s, id).ptr == NULL && cal_series_name(&g_s, id).len == 0);
    csx_series_id(id, 0);
    CHECK(t, cal_series_name(&g_s, id).ptr == NULL && cal_series_name(&g_s, id).len == 0);
    CHECK(t, cal_series_name(NULL, id).ptr == NULL);
    CHECK(t, cal_series_name(&g_s, NULL).ptr == NULL);
}

static void t_event_series_copies_the_series_of_an_event(ctest_t *t) {
    uint8_t id[16], got[16], want[16];
    reset();
    add_in_series(1, 7, 1, 200);
    cfx_id(id, 1);
    csx_series_id(want, 7);
    memset(got, 0xAA, sizeof got);
    CHECK(t, cal_event_series(&g_s, id, got));
    CHECK_EQ_MEM(t, got, 16, want, 16);
}

static void t_event_series_is_false_and_zeroed_without_a_series(ctest_t *t) {
    static const uint8_t zero[16] = {0};
    uint8_t id[16], got[16];
    reset();
    add_in_series(1, 0, 1, 200);
    cfx_id(id, 1);
    memset(got, 0xAA, sizeof got);
    CHECK(t, !cal_event_series(&g_s, id, got));
    CHECK_EQ_MEM(t, got, 16, zero, 16);
    cfx_id(id, 2);
    memset(got, 0xAA, sizeof got);
    CHECK(t, !cal_event_series(&g_s, id, got));
    CHECK_EQ_MEM(t, got, 16, zero, 16);
    memset(got, 0xAA, sizeof got);
    CHECK(t, !cal_event_series(NULL, id, got));
    CHECK_EQ_MEM(t, got, 16, zero, 16);
    CHECK(t, !cal_event_series(&g_s, id, NULL));
}

static void t_list_orders_by_name_bytes_then_id(ctest_t *t) {
    reset();
    set_series(3, "Beta");
    set_series(1, "Alpha Long");
    set_series(9, "Alpha");
    set_series(2, "Beta");
    set_series(5, "");
    CHECK_EQ_U64(t, cal_series_list(&g_s, g_list, CAL_SERIES_CAP), 5);
    CHECK_EQ_U64(t, g_list[0]->id[15], 5);
    CHECK_EQ_U64(t, g_list[1]->id[15], 9);
    CHECK_EQ_U64(t, g_list[2]->id[15], 1);
    CHECK_EQ_U64(t, g_list[3]->id[15], 2);
    CHECK_EQ_U64(t, g_list[4]->id[15], 3);
}

static void t_list_cap_keeps_the_first_and_bad_arguments_give_nothing(ctest_t *t) {
    reset();
    set_series(3, "Gamma");
    set_series(1, "Alpha");
    set_series(2, "Beta");
    CHECK_EQ_U64(t, cal_series_list(&g_s, g_list, 2), 2);
    CHECK_EQ_U64(t, g_list[0]->id[15], 1);
    CHECK_EQ_U64(t, g_list[1]->id[15], 2);
    CHECK_EQ_U64(t, cal_series_list(&g_s, g_list, 0), 0);
    CHECK_EQ_U64(t, cal_series_list(&g_s, NULL, 2), 0);
    CHECK_EQ_U64(t, cal_series_list(NULL, g_list, 2), 0);
    reset();
    CHECK_EQ_U64(t, cal_series_list(&g_s, g_list, 2), 0);
}

static void t_upcoming_counts_published_events_not_ended(ctest_t *t) {
    cal_event_series_t draft = csx_event_series(9, 7);
    uint8_t id[16];
    reset();
    add_in_series(1, 7, 1, 1000);
    add_in_series(2, 7, 1, 999);
    add_in_series(3, 7, 3, 2000);
    add_in_series(4, 8, 1, 2000);
    add_in_series(5, 7, 1, 5000);
    csx_fold(&g_s, CAL_EVENT_SERIES_SET, &draft, sizeof draft);
    csx_series_id(id, 7);
    CHECK_EQ_U64(t, cal_series_upcoming(&g_s, id, 1000), 2);
    CHECK_EQ_U64(t, cal_series_upcoming(&g_s, id, 0), 3);
    CHECK_EQ_U64(t, cal_series_upcoming(&g_s, id, 5001), 0);
    csx_series_id(id, 0);
    CHECK_EQ_U64(t, cal_series_upcoming(&g_s, id, 0), 0);
    CHECK_EQ_U64(t, cal_series_upcoming(NULL, id, 0), 0);
    CHECK_EQ_U64(t, cal_series_upcoming(&g_s, NULL, 0), 0);
}

CTEST_SUITE("cal_series_select",
    {"series_returns_the_record_of_a_known_id", t_series_returns_the_record_of_a_known_id},
    {"series_name_stops_at_the_first_nul", t_series_name_stops_at_the_first_nul},
    {"an_empty_name_is_still_a_known_series", t_an_empty_name_is_still_a_known_series},
    {"a_full_name_has_no_terminator", t_a_full_name_has_no_terminator},
    {"unknown_zero_or_null_series_has_no_name", t_unknown_zero_or_null_series_has_no_name},
    {"event_series_copies_the_series_of_an_event", t_event_series_copies_the_series_of_an_event},
    {"event_series_is_false_and_zeroed_without_a_series", t_event_series_is_false_and_zeroed_without_a_series},
    {"list_orders_by_name_bytes_then_id", t_list_orders_by_name_bytes_then_id},
    {"list_cap_keeps_the_first_and_bad_arguments_give_nothing",
     t_list_cap_keeps_the_first_and_bad_arguments_give_nothing},
    {"upcoming_counts_published_events_not_ended", t_upcoming_counts_published_events_not_ended})
