#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

typedef struct {
    uint16_t id;
    uint8_t cls;
    uint16_t payload;
    const char *name;
} row_t;

static const row_t g_wave1_rows[] = {
    {0x0100, EV_EPHEMERAL, 40, "cal.put_event"},   {0x0101, EV_EPHEMERAL, 72, "cal.put_name"},
    {0x0102, EV_EPHEMERAL, 72, "cal.put_slug"},    {0x0103, EV_EPHEMERAL, 72, "cal.put_brand"},
    {0x0104, EV_EPHEMERAL, 16, "cal.drop_event"},  {0x0110, EV_DURABLE, 40, "cal.event_set"},
    {0x0111, EV_DURABLE, 72, "cal.event_named"},   {0x0112, EV_DURABLE, 72, "cal.event_slugged"},
    {0x0113, EV_DURABLE, 72, "cal.brand_set"},     {0x0114, EV_DURABLE, 16, "cal.event_removed"},
    {0x0115, EV_DURABLE, 24, "cal.rejected"},
};

static const row_t g_wave2_rows[] = {
    {0x0105, EV_EPHEMERAL, 32, "cal.put_event_series"}, {0x0106, EV_EPHEMERAL, 72, "cal.put_series"},
    {0x0107, EV_EPHEMERAL, 16, "cal.drop_series"},      {0x0108, EV_EPHEMERAL, 40, "cal.drop_event_gap"},
    {0x0109, EV_EPHEMERAL, 40, "cal.drop_series_gap"},  {0x0116, EV_DURABLE, 32, "cal.event_series_set"},
    {0x0117, EV_DURABLE, 72, "cal.series_set"},         {0x0118, EV_DURABLE, 16, "cal.series_removed"},
};

static bool row_matches(const ev_type_t *got, const row_t *want) {
    return got->id == want->id && got->ver == 1 && got->cls == want->cls && got->rank == 0 &&
           got->payload == want->payload && strcmp(got->name, want->name) == 0;
}

static void t_new_payload_sizes_and_offsets_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(cal_event_series_t), 32);
    CHECK_EQ_U64(t, offsetof(cal_event_series_t, series), 16);
    CHECK_EQ_U64(t, sizeof(cal_series_t), 72);
    CHECK_EQ_U64(t, offsetof(cal_series_t, name), 16);
    CHECK_EQ_U64(t, sizeof(cal_series_id_t), 16);
    CHECK_EQ_U64(t, sizeof(cal_gap_t), 40);
    CHECK_EQ_U64(t, offsetof(cal_gap_t, before), 16);
    CHECK_EQ_U64(t, offsetof(cal_gap_t, bounds), 32);
    CHECK_EQ_U64(t, offsetof(cal_gap_t, reserved), 33);
}

static void t_new_constants_have_their_values(ctest_t *t) {
    CHECK_EQ_U64(t, CAL_SERIES_CAP, 64);
    CHECK_EQ_U64(t, CAL_GAP_REMOVES_MAX, 8);
    CHECK_EQ_U64(t, CAL_REJECT_BAD_SERIES, 5);
    CHECK_EQ_U64(t, CAL_GAP_FROM_LOWEST, 1);
    CHECK_EQ_U64(t, CAL_GAP_TO_HIGHEST, 2);
}

static void t_first_eleven_rows_are_the_wave1_rows(ctest_t *t) {
    size_t i;
    CHECK(t, cal_n_types >= 11);
    for (i = 0; i < 11 && i < cal_n_types; i++) CHECK(t, row_matches(&cal_types[i], &g_wave1_rows[i]));
}

static void t_eight_new_rows_follow_in_id_order(ctest_t *t) {
    size_t i;
    CHECK_EQ_U64(t, cal_n_types, 19);
    for (i = 0; i < 8 && 11 + i < cal_n_types; i++) CHECK(t, row_matches(&cal_types[11 + i], &g_wave2_rows[i]));
    CHECK(t, ev_table_check(cal_types, cal_n_types));
}

static void t_entry_series_follows_the_wave1_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, offsetof(cal_entry_t, core), 0);
    CHECK_EQ_U64(t, offsetof(cal_entry_t, name), 40);
    CHECK_EQ_U64(t, offsetof(cal_entry_t, slug), 96);
    CHECK_EQ_U64(t, offsetof(cal_entry_t, used), 152);
    CHECK_EQ_U64(t, offsetof(cal_entry_t, series), 153);
    CHECK_EQ_U64(t, sizeof(cal_entry_t), 176);
}

static void t_slice_is_95312_bytes_on_lp64(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(void *), 8);
    CHECK_EQ_U64(t, sizeof(cal_slice_t), 95312);
    CHECK_EQ_U64(t, offsetof(cal_slice_t, brand), 512u * 176u);
    CHECK_EQ_U64(t, offsetof(cal_slice_t, series), 512u * 176u + 8u * 72u + 8u);
}

CTEST_SUITE("cal_series_layout",
    {"new_payload_sizes_and_offsets_are_fixed", t_new_payload_sizes_and_offsets_are_fixed},
    {"new_constants_have_their_values", t_new_constants_have_their_values},
    {"first_eleven_rows_are_the_wave1_rows", t_first_eleven_rows_are_the_wave1_rows},
    {"eight_new_rows_follow_in_id_order", t_eight_new_rows_follow_in_id_order},
    {"entry_series_follows_the_wave1_bytes", t_entry_series_follows_the_wave1_bytes},
    {"slice_is_95312_bytes_on_lp64", t_slice_is_95312_bytes_on_lp64})
