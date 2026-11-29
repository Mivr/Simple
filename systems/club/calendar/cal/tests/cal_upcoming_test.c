#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);

static cal_slice_t g_s;
static const cal_entry_t *g_out[CAL_EVENTS_CAP + 1];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
    memset(g_out, 0, sizeof g_out);
}

static void add(unsigned n, int64_t start, int64_t end, uint8_t brand, uint8_t extra, uint8_t status) {
    cal_event_core_t c = cfx_core(n, start, end, brand);
    c.extra_brands = extra;
    c.status = status;
    cfx_set_event(&g_s, &c);
}

static unsigned id_of(const cal_entry_t *x) {
    return ((unsigned)x->core.id[14] << 8) | x->core.id[15];
}

static void t_orders_by_start_time(ctest_t *t) {
    reset();
    add(1, 300, 400, 1, 0, 1);
    add(2, 100, 400, 1, 0, 1);
    add(3, 200, 400, 1, 0, 1);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, 10), 3);
    CHECK_EQ_U64(t, id_of(g_out[0]), 2);
    CHECK_EQ_U64(t, id_of(g_out[1]), 3);
    CHECK_EQ_U64(t, id_of(g_out[2]), 1);
}

static void t_equal_start_times_order_by_id_bytes(ctest_t *t) {
    reset();
    add(0x0203, 100, 200, 1, 0, 1);
    add(0x0105, 100, 200, 1, 0, 1);
    add(0x0104, 100, 200, 1, 0, 1);
    add(0x0001, 150, 200, 1, 0, 1);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, 10), 4);
    CHECK_EQ_U64(t, id_of(g_out[0]), 0x0104);
    CHECK_EQ_U64(t, id_of(g_out[1]), 0x0105);
    CHECK_EQ_U64(t, id_of(g_out[2]), 0x0203);
    CHECK_EQ_U64(t, id_of(g_out[3]), 0x0001);
}

static void t_end_equal_to_now_is_included(ctest_t *t) {
    reset();
    add(1, 100, 500, 1, 0, 1);
    add(2, 100, 499, 1, 0, 1);
    add(3, 600, 700, 1, 0, 1);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 500, 0, g_out, 10), 2);
    CHECK_EQ_U64(t, id_of(g_out[0]), 1);
    CHECK_EQ_U64(t, id_of(g_out[1]), 3);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 501, 0, g_out, 10), 1);
}

static void t_only_published_entries_are_listed(ctest_t *t) {
    uint8_t status;
    reset();
    for (status = 0; status <= 4; status++) add(status, 100, 200, 1, 0, status);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, 10), 1);
    CHECK_EQ_U64(t, id_of(g_out[0]), 1);
}

static void t_brand_filter_includes_co_organizers(ctest_t *t) {
    reset();
    add(1, 100, 200, 1, 0, 1);
    add(2, 110, 200, 2, 0x01, 1);
    add(3, 120, 200, 3, 0x02, 1);
    add(4, 130, 200, 8, 0x80, 1);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 1, g_out, 10), 2);
    CHECK_EQ_U64(t, id_of(g_out[0]), 1);
    CHECK_EQ_U64(t, id_of(g_out[1]), 2);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 2, g_out, 10), 2);
    CHECK_EQ_U64(t, id_of(g_out[1]), 3);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 8, g_out, 10), 1);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 5, g_out, 10), 0);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 9, g_out, 10), 0);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, 10), 4);
}

static void t_cap_keeps_the_earliest(ctest_t *t) {
    unsigned i;
    reset();
    for (i = 0; i < 20; i++) add(i, (int64_t)(1000 - i * 10), 2000, 1, 0, 1);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, 3), 3);
    CHECK_EQ_U64(t, id_of(g_out[0]), 19);
    CHECK_EQ_U64(t, id_of(g_out[1]), 18);
    CHECK_EQ_U64(t, id_of(g_out[2]), 17);
    CHECK(t, g_out[3] == NULL);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, 1), 1);
    CHECK_EQ_U64(t, id_of(g_out[0]), 19);
}

static void t_full_calendar_lists_every_entry_in_order(ctest_t *t) {
    unsigned i;
    bool sorted = true;
    reset();
    for (i = 0; i < CAL_EVENTS_CAP; i++) add(i, (int64_t)((i * 7919u) % 1000u), 5000, 1, 0, 1);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, CAL_EVENTS_CAP + 1), CAL_EVENTS_CAP);
    for (i = 1; i < CAL_EVENTS_CAP; i++) {
        if (g_out[i - 1]->core.start_utc > g_out[i]->core.start_utc) sorted = false;
    }
    CHECK(t, sorted);
}

static void t_empty_calendar_and_null_arguments_list_nothing(ctest_t *t) {
    reset();
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, 10), 0);
    add(1, 100, 200, 1, 0, 1);
    CHECK_EQ_U64(t, cal_upcoming(NULL, 0, 0, g_out, 10), 0);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, NULL, 10), 0);
    CHECK_EQ_U64(t, cal_upcoming(&g_s, 0, 0, g_out, 0), 0);
    CHECK(t, g_out[0] == NULL);
}

CTEST_SUITE("cal_upcoming",
    {"orders_by_start_time", t_orders_by_start_time},
    {"equal_start_times_order_by_id_bytes", t_equal_start_times_order_by_id_bytes},
    {"end_equal_to_now_is_included", t_end_equal_to_now_is_included},
    {"only_published_entries_are_listed", t_only_published_entries_are_listed},
    {"brand_filter_includes_co_organizers", t_brand_filter_includes_co_organizers},
    {"cap_keeps_the_earliest", t_cap_keeps_the_earliest},
    {"full_calendar_lists_every_entry_in_order", t_full_calendar_lists_every_entry_in_order},
    {"empty_calendar_and_null_arguments_list_nothing", t_empty_calendar_and_null_arguments_list_nothing})
