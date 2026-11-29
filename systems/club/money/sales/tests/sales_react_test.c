#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

ev_t sfx_ev(uint16_t type, const void *payload, size_t bytes);
const ev_type_t *sfx_row(uint16_t id);
int64_t sfx_start(int32_t night);
sales_receipt_t sfx_sale(uint32_t id, int32_t night);
sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
void sfx_amounts(sales_receipt_t *receipt, int32_t cash, int32_t card, int32_t other, int32_t tip);
unsigned sfx_react(const sales_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap);
unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out);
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

static bool refused(const sales_receipt_t *receipt, uint8_t reason) {
    return sfx_refused_with(sfx_put_receipt(&g_s, receipt, g_out), g_out, reason);
}

static unsigned put(const sales_receipt_t *receipt) {
    return sfx_put_receipt(&g_s, receipt, g_out);
}

static void t_valid_receipt_emits_receipt_set_with_corr_and_time(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    ev_t command = sfx_ev(SALES_PUT_RECEIPT, &sale, sizeof sale);
    sales_receipt_t emitted;
    reset();
    command.h.corr = 41;
    command.h.mono_ms = 9000;
    CHECK_EQ_U64(t, sfx_react(&g_s, &command, g_out, 2), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
    CHECK_EQ_U64(t, g_out[0].h.corr, 41);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, 9000);
    CHECK(t, ev_get(&g_out[0], sfx_row(SALES_RECEIPT_SET), &emitted, sizeof emitted));
    CHECK_EQ_MEM(t, &emitted, sizeof emitted, &sale, sizeof sale);
}

static void t_bad_field_refuses_each_malformed_byte(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(0, NIGHT);
    reset();
    CHECK(t, refused(&sale, SALES_REJECT_BAD_FIELD));
    sale = sfx_receipt(11, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_FIELD));
    sale.reg = 4;
    CHECK(t, refused(&sale, SALES_REJECT_BAD_FIELD));
    sale = sfx_sale(11, NIGHT);
    sale.status = 4;
    CHECK(t, refused(&sale, SALES_REJECT_BAD_FIELD));
    sale = sfx_sale(11, NIGHT);
    sale.kind = 3;
    CHECK(t, refused(&sale, SALES_REJECT_BAD_FIELD));
    sale = sfx_sale(11, NIGHT);
    sale.reserved[4] = 1;
    CHECK(t, refused(&sale, SALES_REJECT_BAD_FIELD));
    CHECK_EQ_U64(t, g_s.n_rejected, 6);
}

static void t_bad_night_refuses_ranges_and_completion_times(ctest_t *t) {
    sales_receipt_t open = sfx_receipt(11, SALES_NIGHT_MIN - 1, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    sales_receipt_t sale = sfx_sale(12, NIGHT);
    reset();
    CHECK(t, refused(&open, SALES_REJECT_BAD_NIGHT));
    open.night = SALES_NIGHT_MAX + 1;
    CHECK(t, refused(&open, SALES_REJECT_BAD_NIGHT));
    open.night = NIGHT;
    open.complete_utc = -1;
    CHECK(t, refused(&open, SALES_REJECT_BAD_NIGHT));
    sale.complete_utc = 0;
    CHECK(t, refused(&sale, SALES_REJECT_BAD_NIGHT));
    sale.complete_utc = sfx_start(NIGHT) - 1;
    CHECK(t, refused(&sale, SALES_REJECT_BAD_NIGHT));
    sale.complete_utc = sfx_start(NIGHT + 1);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_NIGHT));
}

static void t_night_bounds_and_open_without_time_are_accepted(ctest_t *t) {
    sales_receipt_t open = sfx_receipt(11, SALES_NIGHT_MIN, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    sales_receipt_t last = sfx_sale(12, SALES_NIGHT_MAX), edges = sfx_sale(13, NIGHT);
    reset();
    CHECK_EQ_U64(t, put(&open), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
    CHECK_EQ_U64(t, put(&last), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
    edges.complete_utc = sfx_start(NIGHT);
    CHECK_EQ_U64(t, put(&edges), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
    edges.complete_utc = sfx_start(NIGHT + 1) - 1;
    CHECK_EQ_U64(t, put(&edges), 0);
}

static void t_bad_amount_refuses_negative_oversized_and_large_tips(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    sfx_amounts(&sale, -1, 0, 0, 0);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_AMOUNT));
    sfx_amounts(&sale, 0, SALES_RECEIPT_MAX_CENTS + 1, 0, 0);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_AMOUNT));
    sfx_amounts(&sale, 0, 0, -5, 0);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_AMOUNT));
    sfx_amounts(&sale, 0, 0, 0, -5);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_AMOUNT));
    sfx_amounts(&sale, 100, 200, 300, 601);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_AMOUNT));
    sfx_amounts(&sale, SALES_RECEIPT_MAX_CENTS, SALES_RECEIPT_MAX_CENTS, SALES_RECEIPT_MAX_CENTS, 600);
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
}

static void t_too_old_refuses_an_unknown_receipt_of_a_frozen_night(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    g_s.frozen_up_to_night = NIGHT;
    CHECK(t, refused(&sale, SALES_REJECT_TOO_OLD));
    sale = sfx_sale(12, NIGHT + 1);
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_RECEIPT_SET);
}

static void t_full_refuses_a_receipt_for_a_new_night(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT + SALES_NIGHTS_CAP);
    reset();
    sfx_fill_nights(&g_s, NIGHT, SALES_NIGHTS_CAP);
    CHECK(t, refused(&sale, SALES_REJECT_FULL));
}

static void t_first_failure_wins_in_check_order(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(0, SALES_NIGHT_MAX + 1);
    reset();
    CHECK(t, refused(&sale, SALES_REJECT_BAD_FIELD));
    sale = sfx_sale(11, SALES_NIGHT_MAX + 1);
    sfx_amounts(&sale, -1, 0, 0, 0);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_NIGHT));
    sfx_fill_nights(&g_s, NIGHT, SALES_NIGHTS_CAP);
    g_s.frozen_up_to_night = SALES_NIGHT_MAX;
    sale = sfx_sale(11, SALES_NIGHT_MAX);
    sfx_amounts(&sale, -1, 0, 0, 0);
    CHECK(t, refused(&sale, SALES_REJECT_BAD_AMOUNT));
    sale = sfx_sale(11, SALES_NIGHT_MAX);
    CHECK(t, refused(&sale, SALES_REJECT_TOO_OLD));
}

static void t_rejection_carries_receipt_night_and_command(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(4321, NIGHT);
    ev_t command;
    sales_rejected_t rejected;
    reset();
    sale.kind = 9;
    command = sfx_ev(SALES_PUT_RECEIPT, &sale, sizeof sale);
    command.h.corr = 7;
    CHECK_EQ_U64(t, sfx_react(&g_s, &command, g_out, 2), 1);
    rejected = sfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, rejected.receipt, 4321);
    CHECK_EQ_I64(t, rejected.night, NIGHT);
    CHECK_EQ_U64(t, rejected.command, SALES_PUT_RECEIPT);
    CHECK_EQ_U64(t, rejected.reason, SALES_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, g_out[0].h.corr, 7);
    CHECK_EQ_U64(t, rejected.reserved[0] | rejected.reserved[4], 0);
}

static void t_void_amounts_are_normalised_before_the_checks(ctest_t *t) {
    sales_receipt_t voided = sfx_receipt(11, NIGHT, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_BAR);
    sales_receipt_t emitted;
    reset();
    sfx_amounts(&voided, -40, 900, SALES_RECEIPT_MAX_CENTS + 9, 99999);
    CHECK_EQ_U64(t, put(&voided), 1);
    CHECK(t, ev_get(&g_out[0], sfx_row(SALES_RECEIPT_SET), &emitted, sizeof emitted));
    CHECK_EQ_I64(t, emitted.cash_cents, 0);
    CHECK_EQ_I64(t, emitted.card_cents, 0);
    CHECK_EQ_I64(t, emitted.other_cents, 0);
    CHECK_EQ_I64(t, emitted.tip_cents, 0);
    CHECK_EQ_U64(t, g_s.nights[0].voided, 1);
}

static void t_same_receipt_twice_emits_nothing(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    sales_receipt_t voided = sfx_receipt(12, NIGHT, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_BAR);
    reset();
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK_EQ_U64(t, put(&sale), 0);
    CHECK_EQ_U64(t, put(&voided), 1);
    sfx_amounts(&voided, 5, 5, 5, 5);
    CHECK_EQ_U64(t, put(&voided), 0);
}

static void t_complete_time_change_alone_emits_nothing(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    reset();
    CHECK_EQ_U64(t, put(&sale), 1);
    sale.complete_utc += 60;
    CHECK_EQ_U64(t, put(&sale), 0);
}

static void t_non_commands_wrong_versions_and_null_emit_nothing(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    ev_t fact = sfx_ev(SALES_RECEIPT_SET, &sale, sizeof sale);
    ev_t wrong = sfx_ev(SALES_PUT_RECEIPT, &sale, sizeof sale);
    ev_t good = sfx_ev(SALES_PUT_RECEIPT, &sale, sizeof sale);
    const void *slices[1] = {&g_s};
    const void *no_slice[1] = {NULL};
    rx_emit_t emit = {g_out, 0, 2};
    reset();
    wrong.h.ver = 2;
    CHECK_EQ_U64(t, sfx_react(&g_s, &fact, g_out, 2), 0);
    CHECK_EQ_U64(t, sfx_react(&g_s, &wrong, g_out, 2), 0);
    sales_react(NULL, &good, &emit);
    sales_react(no_slice, &good, &emit);
    sales_react(slices, NULL, &emit);
    sales_react(slices, &good, NULL);
    CHECK_EQ_U64(t, emit.n, 0);
    sales_react(slices, &good, &emit);
    CHECK_EQ_U64(t, emit.n, 1);
}

static void t_emit_overflow_is_marked_past_the_cap(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(11, NIGHT);
    ev_t command = sfx_ev(SALES_PUT_RECEIPT, &sale, sizeof sale);
    reset();
    sfx_fill_nights(&g_s, NIGHT, 1);
    CHECK_EQ_U64(t, sfx_react(&g_s, &command, g_out, 1), 2);
    CHECK_EQ_U64(t, g_out[0].h.type, SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(t, sfx_react(&g_s, &command, g_out, 2), 2);
}

CTEST_SUITE("sales_react",
    {"valid_receipt_emits_receipt_set_with_corr_and_time", t_valid_receipt_emits_receipt_set_with_corr_and_time},
    {"bad_field_refuses_each_malformed_byte", t_bad_field_refuses_each_malformed_byte},
    {"bad_night_refuses_ranges_and_completion_times", t_bad_night_refuses_ranges_and_completion_times},
    {"night_bounds_and_open_without_time_are_accepted", t_night_bounds_and_open_without_time_are_accepted},
    {"bad_amount_refuses_negative_oversized_and_large_tips", t_bad_amount_refuses_negative_oversized_and_large_tips},
    {"too_old_refuses_an_unknown_receipt_of_a_frozen_night", t_too_old_refuses_an_unknown_receipt_of_a_frozen_night},
    {"full_refuses_a_receipt_for_a_new_night", t_full_refuses_a_receipt_for_a_new_night},
    {"first_failure_wins_in_check_order", t_first_failure_wins_in_check_order},
    {"rejection_carries_receipt_night_and_command", t_rejection_carries_receipt_night_and_command},
    {"void_amounts_are_normalised_before_the_checks", t_void_amounts_are_normalised_before_the_checks},
    {"same_receipt_twice_emits_nothing", t_same_receipt_twice_emits_nothing},
    {"complete_time_change_alone_emits_nothing", t_complete_time_change_alone_emits_nothing},
    {"non_commands_wrong_versions_and_null_emit_nothing", t_non_commands_wrong_versions_and_null_emit_nothing},
    {"emit_overflow_is_marked_past_the_cap", t_emit_overflow_is_marked_past_the_cap})
