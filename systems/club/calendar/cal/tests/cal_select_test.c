#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_event_text_t cfx_text(unsigned n, const char *text);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);
void csx_fold(cal_slice_t *s, uint16_t type, const void *payload, size_t n);

enum {
    NIGHT_DEC_04 = 20791,
    NIGHT_DEC_05 = 20792,
    NIGHT_MAR_28 = 20540,
    NIGHT_MAR_29 = 20541,
    NIGHT_OCT_24 = 20750,
    NIGHT_OCT_25 = 20751
};

static const int64_t DEC_04_NOON = 1796378400;
static const int64_t DEC_04_2200 = 1796414400;
static const int64_t DEC_05_0600 = 1796443200;
static const int64_t DEC_05_NOON = 1796464800;
static const int64_t DEC_06_NOON = 1796551200;
static const int64_t HOUR = 3600;

static cal_slice_t g_s;
static const cal_entry_t *g_out[CAL_EVENTS_CAP];
static const cal_entry_t *g_other[CAL_EVENTS_CAP];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
    memset(g_out, 0, sizeof g_out);
}

static void add(unsigned n, int64_t start, int64_t end) {
    cal_event_core_t c = cfx_core(n, start, end, 1);
    cfx_set_event(&g_s, &c);
}

static unsigned number_of(const cal_entry_t *x) {
    return ((unsigned)x->core.id[14] << 8) | x->core.id[15];
}

static size_t on_night(int32_t night) {
    return cal_events_on_night(&g_s, night, g_out, CAL_EVENTS_CAP);
}

static size_t between(int64_t from, int64_t to) {
    return cal_events_between(&g_s, from, to, g_out, CAL_EVENTS_CAP);
}

static void t_event_returns_used_entries_with_or_without_a_core(ctest_t *t) {
    cal_event_text_t nm = cfx_text(2, "Draft Name");
    uint8_t id[16];
    reset();
    add(1, DEC_04_2200, DEC_05_0600);
    csx_fold(&g_s, CAL_EVENT_NAMED, &nm, sizeof nm);
    cfx_id(id, 1);
    CHECK(t, cal_event(&g_s, id) != NULL && cal_event(&g_s, id)->core.end_utc == DEC_05_0600);
    cfx_id(id, 2);
    CHECK(t, cal_event(&g_s, id) != NULL && cal_event(&g_s, id)->core.brand == 0);
    cfx_id(id, 3);
    CHECK(t, cal_event(&g_s, id) == NULL);
    CHECK(t, cal_event(NULL, id) == NULL);
    CHECK(t, cal_event(&g_s, NULL) == NULL);
}

static void t_a_night_event_belongs_to_the_evening_it_starts(ctest_t *t) {
    reset();
    add(1, DEC_04_2200, DEC_05_0600);
    add(2, DEC_04_2200 + 3 * HOUR, DEC_05_0600 + HOUR);
    CHECK_EQ_I64(t, cal_event_night(&g_s.ev[0]), NIGHT_DEC_04);
    CHECK_EQ_I64(t, cal_event_night(&g_s.ev[1]), NIGHT_DEC_04);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_04), 2);
    CHECK_EQ_U64(t, number_of(g_out[0]), 1);
    CHECK_EQ_U64(t, number_of(g_out[1]), 2);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_05), 0);
}

static void t_a_sale_after_the_event_finds_the_event_of_its_night(ctest_t *t) {
    int64_t sale = DEC_05_0600 + HOUR + 30 * 60;
    reset();
    add(1, DEC_04_2200, DEC_05_0600);
    CHECK_EQ_U64(t, between(sale, sale + 1), 1);
    CHECK_EQ_U64(t, between(DEC_05_NOON - 1, DEC_05_NOON), 1);
    CHECK_EQ_U64(t, between(DEC_05_NOON, DEC_05_NOON + 1), 0);
    CHECK_EQ_U64(t, between(DEC_04_NOON - 1, DEC_04_NOON), 0);
    CHECK_EQ_U64(t, between(DEC_04_NOON - 1, DEC_04_NOON + 1), 1);
}

static void t_an_end_exactly_at_noon_stays_on_one_night(ctest_t *t) {
    reset();
    add(1, DEC_04_2200, DEC_05_NOON);
    add(2, DEC_04_2200, DEC_05_NOON + 1);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_04), 2);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_05), 1);
    CHECK_EQ_U64(t, number_of(g_out[0]), 2);
    CHECK_EQ_I64(t, cal_event_night(g_out[0]), NIGHT_DEC_04);
}

static void t_a_start_exactly_at_the_end_of_the_range_is_outside(ctest_t *t) {
    reset();
    add(1, DEC_05_NOON, DEC_05_NOON + 2 * HOUR);
    CHECK_EQ_U64(t, between(DEC_04_NOON, DEC_05_NOON), 0);
    CHECK_EQ_U64(t, between(DEC_04_NOON, DEC_05_NOON + 1), 1);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_04), 0);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_05), 1);
}

static void t_a_zero_length_event_has_one_night(ctest_t *t) {
    reset();
    add(1, DEC_05_NOON - 1, DEC_05_NOON - 1);
    add(2, DEC_05_NOON, DEC_05_NOON);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_04), 1);
    CHECK_EQ_U64(t, number_of(g_out[0]), 1);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_05), 1);
    CHECK_EQ_U64(t, number_of(g_out[0]), 2);
}

static void t_an_event_over_two_nights_is_on_both(ctest_t *t) {
    reset();
    add(1, DEC_04_2200, DEC_05_NOON + 10 * HOUR);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_04), 1);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_05), 1);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_05 + 1), 0);
    CHECK_EQ_U64(t, between(DEC_06_NOON - 1, DEC_06_NOON + HOUR), 1);
    CHECK_EQ_I64(t, cal_event_night(&g_s.ev[0]), NIGHT_DEC_04);
}

static void t_the_march_night_is_23_hours(ctest_t *t) {
    static const int64_t mar_28_noon = 1774692000, mar_29_noon = 1774774800;
    reset();
    add(1, mar_29_noon - 1, mar_29_noon - 1);
    add(2, mar_29_noon, mar_29_noon);
    add(3, mar_28_noon, mar_28_noon + 8 * HOUR);
    CHECK_EQ_I64(t, mar_29_noon - mar_28_noon, 23 * HOUR);
    CHECK_EQ_I64(t, cal_event_night(&g_s.ev[0]), NIGHT_MAR_28);
    CHECK_EQ_I64(t, cal_event_night(&g_s.ev[1]), NIGHT_MAR_29);
    CHECK_EQ_U64(t, on_night(NIGHT_MAR_28), 2);
    CHECK_EQ_U64(t, number_of(g_out[0]), 3);
    CHECK_EQ_U64(t, on_night(NIGHT_MAR_29), 1);
}

static void t_the_october_night_is_25_hours(ctest_t *t) {
    static const int64_t oct_24_noon = 1792832400, oct_25_noon = 1792922400;
    reset();
    add(1, oct_25_noon - 1, oct_25_noon - 1);
    add(2, oct_25_noon, oct_25_noon + HOUR);
    CHECK_EQ_I64(t, oct_25_noon - oct_24_noon, 25 * HOUR);
    CHECK_EQ_I64(t, cal_event_night(&g_s.ev[0]), NIGHT_OCT_24);
    CHECK_EQ_I64(t, cal_event_night(&g_s.ev[1]), NIGHT_OCT_25);
    CHECK_EQ_U64(t, on_night(NIGHT_OCT_24), 1);
    CHECK_EQ_U64(t, number_of(g_out[0]), 1);
    CHECK_EQ_U64(t, on_night(NIGHT_OCT_25), 1);
    CHECK_EQ_U64(t, number_of(g_out[0]), 2);
}

static void t_entries_without_a_core_are_skipped(ctest_t *t) {
    cal_event_text_t nm = cfx_text(2, "Draft Name");
    reset();
    add(1, 50000, 60000);
    csx_fold(&g_s, CAL_EVENT_NAMED, &nm, sizeof nm);
    CHECK_EQ_U64(t, g_s.n_events, 2);
    CHECK_EQ_U64(t, between(-1000000, 1000000), 1);
    CHECK_EQ_U64(t, number_of(g_out[0]), 1);
    CHECK_EQ_I64(t, cal_event_night(&g_s.ev[1]), INT32_MIN);
    CHECK_EQ_I64(t, cal_event_night(NULL), INT32_MIN);
}

static void t_every_status_is_returned(ctest_t *t) {
    unsigned i;
    reset();
    for (i = 0; i < 5; i++) {
        cal_event_core_t c = cfx_core(i + 1, DEC_04_2200, DEC_05_0600, 1);
        c.status = (uint8_t)i;
        cfx_set_event(&g_s, &c);
    }
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_04), 5);
    for (i = 0; i < 5; i++) CHECK_EQ_U64(t, g_out[i]->core.status, i);
}

static void t_order_is_start_then_id_bytes(ctest_t *t) {
    reset();
    add(3, DEC_04_2200, DEC_05_0600);
    add(1, DEC_04_2200, DEC_05_0600);
    add(4, DEC_04_2200 - HOUR, DEC_05_0600);
    add(2, DEC_04_2200, DEC_05_0600);
    CHECK_EQ_U64(t, on_night(NIGHT_DEC_04), 4);
    CHECK_EQ_U64(t, number_of(g_out[0]), 4);
    CHECK_EQ_U64(t, number_of(g_out[1]), 1);
    CHECK_EQ_U64(t, number_of(g_out[2]), 2);
    CHECK_EQ_U64(t, number_of(g_out[3]), 3);
}

static void t_cap_keeps_the_first_in_order(ctest_t *t) {
    unsigned i;
    reset();
    for (i = 6; i >= 1; i--) add(i, DEC_04_2200 + (int64_t)i, DEC_05_0600);
    CHECK_EQ_U64(t, cal_events_between(&g_s, DEC_04_NOON, DEC_05_NOON, g_out, 2), 2);
    CHECK_EQ_U64(t, number_of(g_out[0]), 1);
    CHECK_EQ_U64(t, number_of(g_out[1]), 2);
    CHECK_EQ_U64(t, cal_events_on_night(&g_s, NIGHT_DEC_04, g_out, 1), 1);
    CHECK_EQ_U64(t, number_of(g_out[0]), 1);
}

static void t_bad_arguments_give_nothing(ctest_t *t) {
    reset();
    add(1, DEC_04_2200, DEC_05_0600);
    CHECK_EQ_U64(t, cal_events_between(NULL, DEC_04_NOON, DEC_05_NOON, g_out, 4), 0);
    CHECK_EQ_U64(t, cal_events_between(&g_s, DEC_04_NOON, DEC_05_NOON, NULL, 4), 0);
    CHECK_EQ_U64(t, cal_events_between(&g_s, DEC_04_NOON, DEC_05_NOON, g_out, 0), 0);
    CHECK_EQ_U64(t, between(DEC_05_NOON, DEC_05_NOON), 0);
    CHECK_EQ_U64(t, between(DEC_05_NOON, DEC_04_NOON), 0);
    CHECK_EQ_U64(t, cal_events_on_night(NULL, NIGHT_DEC_04, g_out, 4), 0);
    CHECK_EQ_U64(t, cal_events_on_night(&g_s, NIGHT_DEC_04, NULL, 4), 0);
    CHECK_EQ_U64(t, cal_events_on_night(&g_s, NIGHT_DEC_04, g_out, 0), 0);
    CHECK_EQ_U64(t, on_night(INT32_MAX), 0);
    CHECK_EQ_U64(t, on_night(INT32_MIN), 0);
}

static void t_on_night_equals_between_of_the_night_bounds(ctest_t *t) {
    static const int64_t starts[] = {1796378400, 1796464800, 1796551200, 1796637600};
    int32_t k;
    reset();
    add(1, DEC_04_2200, DEC_05_0600);
    add(2, DEC_04_2200, DEC_05_NOON + 10 * HOUR);
    add(3, DEC_05_NOON, DEC_05_NOON);
    add(4, DEC_06_NOON + HOUR, DEC_06_NOON + 2 * HOUR);
    for (k = 0; k < 3; k++) {
        size_t a = on_night(NIGHT_DEC_04 + k);
        size_t b = cal_events_between(&g_s, starts[k], starts[k + 1], g_other, CAL_EVENTS_CAP);
        CHECK_EQ_U64(t, a, b);
        CHECK_EQ_MEM(t, g_out, a * sizeof g_out[0], g_other, b * sizeof g_other[0]);
    }
}

CTEST_SUITE("cal_select",
    {"event_returns_used_entries_with_or_without_a_core", t_event_returns_used_entries_with_or_without_a_core},
    {"a_night_event_belongs_to_the_evening_it_starts", t_a_night_event_belongs_to_the_evening_it_starts},
    {"a_sale_after_the_event_finds_the_event_of_its_night", t_a_sale_after_the_event_finds_the_event_of_its_night},
    {"an_end_exactly_at_noon_stays_on_one_night", t_an_end_exactly_at_noon_stays_on_one_night},
    {"a_start_exactly_at_the_end_of_the_range_is_outside", t_a_start_exactly_at_the_end_of_the_range_is_outside},
    {"a_zero_length_event_has_one_night", t_a_zero_length_event_has_one_night},
    {"an_event_over_two_nights_is_on_both", t_an_event_over_two_nights_is_on_both},
    {"the_march_night_is_23_hours", t_the_march_night_is_23_hours},
    {"the_october_night_is_25_hours", t_the_october_night_is_25_hours},
    {"entries_without_a_core_are_skipped", t_entries_without_a_core_are_skipped},
    {"every_status_is_returned", t_every_status_is_returned},
    {"order_is_start_then_id_bytes", t_order_is_start_then_id_bytes},
    {"cap_keeps_the_first_in_order", t_cap_keeps_the_first_in_order},
    {"bad_arguments_give_nothing", t_bad_arguments_give_nothing},
    {"on_night_equals_between_of_the_night_bounds", t_on_night_equals_between_of_the_night_bounds})
