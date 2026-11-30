#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"

enum { NIGHT = CPFX_NIGHT };

static cardpay_slice_t g_slice;
static ev_t g_out[4];

static void reset(void) {
    memset(&g_slice, 0, sizeof g_slice);
    memset(g_out, 0, sizeof g_out);
}

static unsigned react_sale(const cardpay_sale_t *sale) {
    ev_t command = cpfx_ev(CARDPAY_PUT_SALE, sale, sizeof *sale);
    return cpfx_react(&g_slice, &command, g_out, CARDPAY_MAX_EMIT);
}

static bool refused(const cardpay_sale_t *sale, uint8_t reason) {
    return cpfx_refused_with(react_sale(sale), g_out, reason);
}

static void t_a_new_sale_becomes_a_sale_set_with_the_payload_as_received(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, 4250);
    cardpay_sale_t emitted;
    ev_t command = cpfx_ev(CARDPAY_PUT_SALE, &sale, sizeof sale);
    reset();
    command.h.corr = 77;
    command.h.mono_ms = 123456;
    CHECK_EQ_U64(test, cpfx_react(&g_slice, &command, g_out, CARDPAY_MAX_EMIT), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    CHECK_EQ_U64(test, g_out[0].h.corr, 77);
    CHECK_EQ_U64(test, g_out[0].h.mono_ms, 123456);
    emitted = cpfx_sale_of(&g_out[0]);
    CHECK_EQ_MEM(test, &emitted, sizeof emitted, &sale, sizeof sale);
}

static void t_bad_fields_are_refused_bad_field(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, 4250);
    reset();
    memset(sale.sale_id, 0, sizeof sale.sale_id);
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_FIELD));
    sale = cpfx_sale(1, NIGHT, 4250);
    sale.status = 0;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_FIELD));
    sale.status = CARDPAY_STATUS_OTHER + 1;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_FIELD));
    sale = cpfx_sale(1, NIGHT, 4250);
    sale.flags = 4;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_FIELD));
    sale = cpfx_sale(1, NIGHT, 4250);
    sale.reserved = 1;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_FIELD));
}

static void t_every_status_and_both_flags_are_accepted(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, 4250);
    uint8_t status;
    reset();
    sale.flags = CARDPAY_FLAG_TILL | CARDPAY_FLAG_HAS_PARENT;
    for (status = CARDPAY_STATUS_FINISHED; status <= CARDPAY_STATUS_OTHER; status++) {
        sale.status = status;
        CHECK_EQ_U64(test, react_sale(&sale), 1);
        CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    }
}

static void t_bad_nights_are_refused_bad_night(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale_at(1, cpfx_evening(CARDPAY_NIGHT_MIN - 1), 4250);
    reset();
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_NIGHT));
    sale = cpfx_sale_at(1, cpfx_evening(CARDPAY_NIGHT_MAX + 1), 4250);
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_NIGHT));
    sale = cpfx_sale(1, NIGHT, 4250);
    sale.ins_utc = 0;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_NIGHT));
    sale.ins_utc = -7200;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_NIGHT));
    sale = cpfx_sale(1, NIGHT, 4250);
    sale.night = NIGHT + 1;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_NIGHT));
}

static void t_the_night_boundary_follows_noon_local_time(ctest_t *test) {
    cardpay_sale_t before_noon = cpfx_sale_at(1, cpfx_start(NIGHT + 1) - 1, 900);
    cardpay_sale_t at_noon = cpfx_sale_at(2, cpfx_start(NIGHT + 1), 900);
    reset();
    CHECK_EQ_I64(test, before_noon.night, NIGHT);
    CHECK_EQ_I64(test, at_noon.night, NIGHT + 1);
    CHECK_EQ_U64(test, react_sale(&before_noon), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    at_noon.night = NIGHT;
    CHECK(test, refused(&at_noon, CARDPAY_REJECT_BAD_NIGHT));
}

static void t_bad_amounts_are_refused_bad_amount(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, CARDPAY_SALE_MAX_CENTS + 1);
    reset();
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_AMOUNT));
    sale.amount_cents = -CARDPAY_SALE_MAX_CENTS - 1;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_AMOUNT));
    sale.amount_cents = INT32_MIN;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_AMOUNT));
    sale = cpfx_sale(1, NIGHT, -500);
    sale.tip_cents = 501;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_AMOUNT));
    sale.tip_cents = -1;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_AMOUNT));
    sale = cpfx_sale(1, NIGHT, 500);
    sale.commission_cents = -1;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_AMOUNT));
    sale.commission_cents = CARDPAY_SALE_MAX_CENTS + 1;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_AMOUNT));
}

static void t_amounts_at_their_limits_are_accepted(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, -CARDPAY_SALE_MAX_CENTS);
    reset();
    sale.tip_cents = CARDPAY_SALE_MAX_CENTS;
    sale.commission_cents = CARDPAY_SALE_MAX_CENTS;
    CHECK_EQ_U64(test, react_sale(&sale), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    sale.amount_cents = CARDPAY_SALE_MAX_CENTS;
    CHECK_EQ_U64(test, react_sale(&sale), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
}

static void t_checks_run_in_the_contract_order(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, CARDPAY_SALE_MAX_CENTS + 1);
    reset();
    sale.night = NIGHT + 3;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_NIGHT));
    sale.reserved = 9;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_FIELD));
}

static void t_a_rejection_carries_the_sale_the_received_night_and_the_command(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(9, NIGHT, 4250);
    cardpay_rejected_t rejected;
    reset();
    sale.night = NIGHT + 2;
    CHECK(test, refused(&sale, CARDPAY_REJECT_BAD_NIGHT));
    rejected = cpfx_rejected(&g_out[0]);
    CHECK_EQ_MEM(test, rejected.sale, sizeof rejected.sale, sale.sale_id, sizeof sale.sale_id);
    CHECK_EQ_I64(test, rejected.night, NIGHT + 2);
    CHECK_EQ_U64(test, rejected.command, CARDPAY_PUT_SALE);
    CHECK_EQ_U64(test, rejected.reserved, 0);
}

static void t_the_same_sale_again_produces_nothing_and_any_changed_byte_a_fact(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, 4250);
    reset();
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &sale, g_out), 1);
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &sale, g_out), 0);
    sale.terminal = 16002;
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &sale, g_out), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_SALE_SET);
    sale.ins_utc += 1;
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &sale, g_out), 1);
    CHECK_EQ_U64(test, cpfx_put_sale(&g_slice, &sale, g_out), 0);
}

static unsigned react_mark(int64_t up_to_utc) {
    return cpfx_put_mark(&g_slice, up_to_utc, g_out);
}

static void t_a_mark_outside_the_valid_range_is_refused_bad_time(ctest_t *test) {
    int64_t last_end = cpfx_start(CARDPAY_NIGHT_MAX + 1);
    cardpay_rejected_t rejected;
    uint8_t zero[CLUB_ID_BYTES] = {0};
    reset();
    CHECK(test, cpfx_refused_with(react_mark(0), g_out, CARDPAY_REJECT_BAD_TIME));
    CHECK(test, cpfx_refused_with(react_mark(-1), g_out, CARDPAY_REJECT_BAD_TIME));
    CHECK(test, cpfx_refused_with(react_mark(last_end), g_out, CARDPAY_REJECT_BAD_TIME));
    rejected = cpfx_rejected(&g_out[0]);
    CHECK_EQ_MEM(test, rejected.sale, sizeof rejected.sale, zero, sizeof zero);
    CHECK_EQ_I64(test, rejected.night, 0);
    CHECK_EQ_U64(test, rejected.command, CARDPAY_PUT_TAKEN_UP_TO);
    CHECK_EQ_U64(test, react_mark(last_end - 1), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_TAKEN_UP_TO);
}

static void t_a_mark_needs_600_seconds_within_one_night(ctest_t *test) {
    int64_t first = cpfx_evening(NIGHT);
    reset();
    CHECK_EQ_U64(test, react_mark(first), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, CARDPAY_TAKEN_UP_TO);
    CHECK_EQ_U64(test, react_mark(first), 0);
    CHECK_EQ_U64(test, react_mark(first - 3600), 0);
    CHECK_EQ_U64(test, react_mark(first + CARDPAY_TAKEN_STEP_S - 1), 0);
    CHECK_EQ_U64(test, react_mark(first + CARDPAY_TAKEN_STEP_S), 1);
    CHECK_EQ_I64(test, cardpay_taken_up_to(&g_slice), first + CARDPAY_TAKEN_STEP_S);
}

static void t_a_mark_crossing_the_night_boundary_is_taken_at_once(ctest_t *test) {
    int64_t boundary = cpfx_start(NIGHT + 1);
    reset();
    CHECK_EQ_U64(test, react_mark(boundary - 60), 1);
    CHECK(test, !cardpay_night_final(&g_slice, NIGHT));
    CHECK_EQ_U64(test, react_mark(boundary), 1);
    CHECK(test, cardpay_night_final(&g_slice, NIGHT));
    CHECK_EQ_U64(test, react_mark(boundary + 1), 0);
}

static void t_a_wrong_version_a_fact_and_null_arguments_produce_nothing(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, 4250);
    ev_t command = cpfx_ev(CARDPAY_PUT_SALE, &sale, sizeof sale);
    ev_t fact = cpfx_ev(CARDPAY_SALE_SET, &sale, sizeof sale);
    const void *slices[1] = {NULL};
    rx_emit_t emit = {g_out, 0, CARDPAY_MAX_EMIT};
    reset();
    command.h.ver = CARDPAY_TYPE_VERSION + 1;
    CHECK_EQ_U64(test, cpfx_react(&g_slice, &command, g_out, CARDPAY_MAX_EMIT), 0);
    CHECK_EQ_U64(test, cpfx_react(&g_slice, &fact, g_out, CARDPAY_MAX_EMIT), 0);
    cardpay_react(slices, &fact, &emit);
    cardpay_react(NULL, &fact, &emit);
    command.h.ver = CARDPAY_TYPE_VERSION;
    slices[0] = &g_slice;
    cardpay_react(slices, NULL, &emit);
    cardpay_react(slices, &command, NULL);
    CHECK_EQ_U64(test, emit.n, 0);
}

static void t_a_full_emit_buffer_is_reported_as_overflow(ctest_t *test) {
    cardpay_sale_t sale = cpfx_sale(1, NIGHT, 4250);
    ev_t command = cpfx_ev(CARDPAY_PUT_SALE, &sale, sizeof sale);
    reset();
    CHECK_EQ_U64(test, cpfx_react(&g_slice, &command, g_out, 0), 1);
}

CTEST_SUITE("cardpay_react",
    {"a_new_sale_becomes_a_sale_set_with_the_payload_as_received",
     t_a_new_sale_becomes_a_sale_set_with_the_payload_as_received},
    {"bad_fields_are_refused_bad_field", t_bad_fields_are_refused_bad_field},
    {"every_status_and_both_flags_are_accepted", t_every_status_and_both_flags_are_accepted},
    {"bad_nights_are_refused_bad_night", t_bad_nights_are_refused_bad_night},
    {"the_night_boundary_follows_noon_local_time", t_the_night_boundary_follows_noon_local_time},
    {"bad_amounts_are_refused_bad_amount", t_bad_amounts_are_refused_bad_amount},
    {"amounts_at_their_limits_are_accepted", t_amounts_at_their_limits_are_accepted},
    {"checks_run_in_the_contract_order", t_checks_run_in_the_contract_order},
    {"a_rejection_carries_the_sale_the_received_night_and_the_command",
     t_a_rejection_carries_the_sale_the_received_night_and_the_command},
    {"the_same_sale_again_produces_nothing_and_any_changed_byte_a_fact",
     t_the_same_sale_again_produces_nothing_and_any_changed_byte_a_fact},
    {"a_mark_outside_the_valid_range_is_refused_bad_time", t_a_mark_outside_the_valid_range_is_refused_bad_time},
    {"a_mark_needs_600_seconds_within_one_night", t_a_mark_needs_600_seconds_within_one_night},
    {"a_mark_crossing_the_night_boundary_is_taken_at_once", t_a_mark_crossing_the_night_boundary_is_taken_at_once},
    {"a_wrong_version_a_fact_and_null_arguments_produce_nothing",
     t_a_wrong_version_a_fact_and_null_arguments_produce_nothing},
    {"a_full_emit_buffer_is_reported_as_overflow", t_a_full_emit_buffer_is_reported_as_overflow})
