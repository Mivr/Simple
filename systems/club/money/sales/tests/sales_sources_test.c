#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

ev_t sfx_ev(uint16_t type, const void *payload, size_t bytes);
const ev_type_t *sfx_row(uint16_t id);
int64_t sfx_start(int32_t night);
sales_receipt_t sfx_sale(uint32_t id, int32_t night);
sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
sales_night_totals_t sfx_totals(int32_t night, int64_t bar, int64_t door);
unsigned sfx_deliver(sales_slice_t *slice, const ev_t *command, ev_t *out);
unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out);
unsigned sfx_put_totals(sales_slice_t *slice, int32_t night, int64_t bar, int64_t door, ev_t *out);
unsigned sfx_put_mark(sales_slice_t *slice, int64_t up_to_utc, ev_t *out);
sales_rejected_t sfx_rejected(const ev_t *event);
bool sfx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason);
void sfx_fill_nights(sales_slice_t *slice, int32_t first, unsigned count);

enum { NIGHT = 20792 };

static sales_slice_t g_s;
static ev_t g_out[4];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
    memset(g_out, 0, sizeof g_out);
}

static unsigned totals(int32_t night, int64_t bar, int64_t door) {
    return sfx_put_totals(&g_s, night, bar, door, g_out);
}

static unsigned mark(int64_t up_to_utc) {
    return sfx_put_mark(&g_s, up_to_utc, g_out);
}

static void t_night_totals_set_then_same_totals_emit_nothing(ctest_t *t) {
    reset();
    CHECK_EQ_U64(t, totals(NIGHT, 70000, 28000), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_NIGHT_TOTALS_SET);
    CHECK_EQ_U64(t, totals(NIGHT, 70000, 28000), 0);
    CHECK_EQ_U64(t, totals(NIGHT, 70000, 28001), 1);
    CHECK_EQ_I64(t, g_s.nights[0].door_cents, 28001);
}

static void t_night_totals_refusals_in_check_order(ctest_t *t) {
    sales_night_totals_t bad = sfx_totals(SALES_NIGHT_MAX + 1, -1, 0);
    ev_t command;
    reset();
    bad.reserved = 1;
    command = sfx_ev(SALES_PUT_NIGHT_TOTALS, &bad, sizeof bad);
    CHECK(t, sfx_refused_with(sfx_deliver(&g_s, &command, g_out), g_out, SALES_REJECT_BAD_FIELD));
    CHECK(t, sfx_refused_with(totals(SALES_NIGHT_MIN - 1, -1, 0), g_out, SALES_REJECT_BAD_NIGHT));
    CHECK(t, sfx_refused_with(totals(NIGHT, -1, 0), g_out, SALES_REJECT_BAD_AMOUNT));
    CHECK(t, sfx_refused_with(totals(NIGHT, 0, SALES_NIGHT_MAX_CENTS + 1), g_out, SALES_REJECT_BAD_AMOUNT));
    CHECK_EQ_U64(t, totals(NIGHT, SALES_NIGHT_MAX_CENTS, 0), 1);
    CHECK_EQ_U64(t, g_s.n_rejected, 4);
}

static void t_night_totals_rejection_carries_night_and_no_receipt(ctest_t *t) {
    sales_rejected_t rejected;
    reset();
    CHECK_EQ_U64(t, totals(NIGHT, -3, 0), 1);
    rejected = sfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, rejected.receipt, 0);
    CHECK_EQ_I64(t, rejected.night, NIGHT);
    CHECK_EQ_U64(t, rejected.command, SALES_PUT_NIGHT_TOTALS);
}

static void t_totals_then_receipt_drops_the_totals_first(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    sales_night_totals_t dropped;
    reset();
    CHECK_EQ_U64(t, totals(NIGHT, 70000, 28000), 1);
    CHECK_EQ_U64(t, sfx_put_receipt(&g_s, &sale, g_out), 2);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(t, g_out[1].h.type, SALES_RECEIPT_SET);
    CHECK(t, ev_get(&g_out[0], sfx_row(SALES_NIGHT_TOTALS_DROPPED), &dropped, sizeof dropped));
    CHECK_EQ_I64(t, dropped.night, NIGHT);
    CHECK_EQ_I64(t, dropped.bar_cents, 70000);
    CHECK_EQ_I64(t, dropped.door_cents, 28000);
    CHECK_EQ_U64(t, g_s.nights[0].source, SALES_SOURCE_RECEIPTS);
    CHECK_EQ_U64(t, g_s.nights[0].totals_dropped, 1);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 4450);
    CHECK_EQ_I64(t, g_s.nights[0].door_cents, 0);
}

static void t_an_open_receipt_also_drops_the_totals(ctest_t *t) {
    sales_receipt_t open = sfx_receipt(11, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    reset();
    CHECK_EQ_U64(t, totals(NIGHT, 70000, 28000), 1);
    CHECK_EQ_U64(t, sfx_put_receipt(&g_s, &open, g_out), 2);
    CHECK_EQ_U64(t, g_s.nights[0].source, SALES_SOURCE_RECEIPTS);
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents + g_s.nights[0].door_cents, 0);
}

static void t_receipt_then_totals_is_refused_has_receipts(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    CHECK_EQ_U64(t, sfx_put_receipt(&g_s, &sale, g_out), 1);
    CHECK(t, sfx_refused_with(totals(NIGHT, 70000, 28000), g_out, SALES_REJECT_HAS_RECEIPTS));
    CHECK_EQ_I64(t, g_s.nights[0].bar_cents, 4450);
    CHECK_EQ_U64(t, g_s.nights[0].totals_dropped, 0);
}

static void t_night_totals_for_a_new_night_in_a_full_table_is_refused_full(ctest_t *t) {
    reset();
    sfx_fill_nights(&g_s, NIGHT, SALES_NIGHTS_CAP);
    CHECK(t, sfx_refused_with(totals(NIGHT + SALES_NIGHTS_CAP, 1, 1), g_out, SALES_REJECT_FULL));
    CHECK_EQ_U64(t, totals(NIGHT, 1, 1), 1);
}

static void t_first_mark_is_a_fact(ctest_t *t) {
    reset();
    CHECK_EQ_U64(t, mark(sfx_start(NIGHT) + 3600), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_TAKEN_UP_TO);
    CHECK_EQ_I64(t, g_s.taken_up_to_utc, sfx_start(NIGHT) + 3600);
}

static void t_mark_step_under_600_s_in_one_night_emits_nothing(ctest_t *t) {
    int64_t first = sfx_start(NIGHT) + 3600;
    reset();
    CHECK_EQ_U64(t, mark(first), 1);
    CHECK_EQ_U64(t, mark(first + SALES_TAKEN_STEP_S - 1), 0);
    CHECK_EQ_I64(t, g_s.taken_up_to_utc, first);
}

static void t_mark_step_of_600_s_is_a_fact(ctest_t *t) {
    int64_t first = sfx_start(NIGHT) + 3600;
    reset();
    CHECK_EQ_U64(t, mark(first), 1);
    CHECK_EQ_U64(t, mark(first + SALES_TAKEN_STEP_S), 1);
    CHECK_EQ_I64(t, g_s.taken_up_to_utc, first + SALES_TAKEN_STEP_S);
}

static void t_mark_crossing_a_night_end_under_600_s_is_a_fact(ctest_t *t) {
    int64_t end = sfx_start(NIGHT + 1);
    reset();
    CHECK_EQ_U64(t, mark(end - 100), 1);
    CHECK_EQ_U64(t, mark(end), 1);
    CHECK_EQ_I64(t, g_s.taken_up_to_utc, end);
}

static void t_earlier_or_equal_mark_emits_nothing(ctest_t *t) {
    int64_t first = sfx_start(NIGHT) + 3600;
    reset();
    CHECK_EQ_U64(t, mark(first), 1);
    CHECK_EQ_U64(t, mark(first), 0);
    CHECK_EQ_U64(t, mark(first - 7200), 0);
}

static void t_bad_time_refuses_marks_outside_the_valid_range(ctest_t *t) {
    int64_t last_end = sfx_start(SALES_NIGHT_MAX + 1);
    sales_rejected_t rejected;
    reset();
    CHECK(t, sfx_refused_with(mark(0), g_out, SALES_REJECT_BAD_TIME));
    CHECK(t, sfx_refused_with(mark(-5), g_out, SALES_REJECT_BAD_TIME));
    CHECK(t, sfx_refused_with(mark(last_end), g_out, SALES_REJECT_BAD_TIME));
    rejected = sfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, rejected.receipt, 0);
    CHECK_EQ_I64(t, rejected.night, 0);
    CHECK_EQ_U64(t, rejected.command, SALES_PUT_TAKEN_UP_TO);
    CHECK_EQ_U64(t, mark(last_end - 1), 1);
    CHECK_EQ_U64(t, g_s.n_rejected, 3);
}

CTEST_SUITE("sales_sources",
    {"night_totals_set_then_same_totals_emit_nothing", t_night_totals_set_then_same_totals_emit_nothing},
    {"night_totals_refusals_in_check_order", t_night_totals_refusals_in_check_order},
    {"night_totals_rejection_carries_night_and_no_receipt", t_night_totals_rejection_carries_night_and_no_receipt},
    {"totals_then_receipt_drops_the_totals_first", t_totals_then_receipt_drops_the_totals_first},
    {"an_open_receipt_also_drops_the_totals", t_an_open_receipt_also_drops_the_totals},
    {"receipt_then_totals_is_refused_has_receipts", t_receipt_then_totals_is_refused_has_receipts},
    {"night_totals_for_new_night_in_full_table_is_refused_full",
     t_night_totals_for_a_new_night_in_a_full_table_is_refused_full},
    {"first_mark_is_a_fact", t_first_mark_is_a_fact},
    {"mark_step_under_600_s_in_one_night_emits_nothing", t_mark_step_under_600_s_in_one_night_emits_nothing},
    {"mark_step_of_600_s_is_a_fact", t_mark_step_of_600_s_is_a_fact},
    {"mark_crossing_a_night_end_under_600_s_is_a_fact", t_mark_crossing_a_night_end_under_600_s_is_a_fact},
    {"earlier_or_equal_mark_emits_nothing", t_earlier_or_equal_mark_emits_nothing},
    {"bad_time_refuses_marks_outside_the_valid_range", t_bad_time_refuses_marks_outside_the_valid_range})
