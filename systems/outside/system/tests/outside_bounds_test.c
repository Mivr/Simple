#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/system/outside_system.h"
#include "systems/outside/system/tests/outside_bench.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

enum {
    ICASH_TICK_BOUND = 677056,
    D1_TICK_BOUND = 697016,
    VIVA_TICK_BOUND = 573992,
    SYNC_TICK_BOUND = 262976,
    ICASH_ANSWERED_BOUND = 128848,
    D1_ANSWERED_BOUND = 221656,
    VIVA_ANSWERED_BOUND = 101832,
    BLOB_STORED_BOUND = 104,
    STARTED_BOUND = 288648,
    REFUSED_BOUND = 1232,
    LARGEST_BOUND = D1_TICK_BOUND,
    BOUND_STEP_BYTES = 1048576
};

typedef struct routed_bound {
    uint16_t kind;
    uint64_t bound;
} routed_bound;

static const routed_bound routed_bounds[] = {
    {OUTSIDE_FOREIGN_CALL_REQUEST_3, 197744},
    {OUTSIDE_FOREIGN_ENDPOINTS_VERDICT, 112},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, 216},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, 144},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED, 144},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, 136},
    {OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET, 96},
    {OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, 144},
    {OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED, 80},
    {OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, 1640},
    {OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, 192},
    {OUTSIDE_FOREIGN_RESERVATIONS_FAILED, 192},
    {OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, 128},
    {OUTSIDE_FOREIGN_RESERVATIONS_SET, 1648},
    {OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, 80},
    {OUTSIDE_FOREIGN_POS_GROUP_SET, 184},
    {OUTSIDE_FOREIGN_POS_GROUP_DROPPED, 72},
    {OUTSIDE_FOREIGN_POS_CHANGE_SET, 152},
    {OUTSIDE_FOREIGN_POS_CHANGE_NAMED, 128},
    {OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, 88},
    {OUTSIDE_FOREIGN_POS_CHANGE_FAILED, 136},
    {OUTSIDE_FOREIGN_POS_CATEGORY_SET, 192},
    {OUTSIDE_FOREIGN_POS_CATEGORY_GONE, 72},
    {OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, 192},
    {OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, 144},
    {OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, 136},
    {OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED, 72},
    {OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, 104},
    {OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO, 72},
    {OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, 168},
    {OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, 128},
    {OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, 112},
    {OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, 136},
    {OUTSIDE_FOREIGN_NOTIFY_OPENED, 184},
    {OUTSIDE_FOREIGN_NOTIFY_REJECTED, 144},
    {OUTSIDE_FOREIGN_POS_ITEM_SET, 128},
    {OUTSIDE_FOREIGN_POS_ITEM_GONE, 72},
    {OUTSIDE_FOREIGN_POS_ITEM_DROPPED, 72},
    {SYNC_SIGNIN_FETCH_STATUS, 80},
};

static outside_bench bench;

static bool build_strict(void) {
    outside_bench_describe(&bench);
    return outside_bench_build(&bench, EVWIRE_STRICT) == EVPLAN_OK;
}

static uint64_t bound_of(uint16_t kind, bool routed) {
    return evplan_step_bound(&bench.plan, OUTSIDE_BENCH_OUTSIDE, kind, routed);
}

static void t_the_tick_bounds_are_pinned(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, bound_of(ICASH_CLOCK_TICK, false), ICASH_TICK_BOUND);
    CHECK_EQ_U64(test, bound_of(D1_CLOCK_TICK, false), D1_TICK_BOUND);
    CHECK_EQ_U64(test, bound_of(VIVA_CLOCK_TICK, false), VIVA_TICK_BOUND);
    CHECK_EQ_U64(test, bound_of(SYNC_CLOCK_TICK, false), SYNC_TICK_BOUND);
}

static void t_the_answer_bounds_are_pinned(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, bound_of(ICASH_OUTCALL_ANSWERED, false), ICASH_ANSWERED_BOUND);
    CHECK_EQ_U64(test, bound_of(D1_OUTCALL_ANSWERED, false), D1_ANSWERED_BOUND);
    CHECK_EQ_U64(test, bound_of(VIVA_OUTCALL_ANSWERED, false), VIVA_ANSWERED_BOUND);
}

static void t_the_blob_notice_bounds_are_pinned(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, bound_of(ICASH_IO_BLOB_STORED, false), BLOB_STORED_BOUND);
    CHECK_EQ_U64(test, bound_of(D1_IO_BLOB_STORED, false), BLOB_STORED_BOUND);
    CHECK_EQ_U64(test, bound_of(VIVA_IO_BLOB_STORED, false), BLOB_STORED_BOUND);
}

static void t_the_start_and_refusal_bounds_are_pinned(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, bound_of(EV_KIND_STARTED, false), STARTED_BOUND);
    CHECK_EQ_U64(test, bound_of(EV_KIND_STEP_REFUSED, true), REFUSED_BOUND);
}

static void t_the_routed_bounds_of_the_foreign_kinds_are_pinned(ctest_t *test) {
    CHECK(test, build_strict());
    for (uint16_t index = 0; index < sizeof routed_bounds / sizeof routed_bounds[0]; index++) {
        CHECK_EQ_U64(test, bound_of(routed_bounds[index].kind, true), routed_bounds[index].bound);
    }
}

static uint64_t largest_bound(void) {
    uint64_t largest = bound_of(EV_KIND_STARTED, false);
    for (uint16_t index = 0; index < outside_system.input_count; index++) {
        uint64_t input = bound_of(outside_system.inputs[index].kind, false);
        if (input > largest) largest = input;
    }
    for (uint16_t index = 0; index < sizeof routed_bounds / sizeof routed_bounds[0]; index++) {
        uint64_t routed = bound_of(routed_bounds[index].kind, true);
        if (routed > largest) largest = routed;
    }
    return largest;
}

static void t_the_tick_of_d1_is_the_largest_bound(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, largest_bound(), LARGEST_BOUND);
}

static void t_the_bound_with_a_refusal_is_below_step_bytes(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK(test, largest_bound() + EV_STEP_REFUSAL_BYTES <= outside_system.step_bytes);
    CHECK_EQ_U64(test, evplan_step_bytes(&bench.plan, OUTSIDE_BENCH_OUTSIDE), outside_system.step_bytes);
}

static void t_the_power_of_two_above_the_bound_is_one_mebibyte(ctest_t *test) {
    uint64_t power = 1;
    CHECK(test, build_strict());
    while (power < largest_bound() + EV_STEP_REFUSAL_BYTES) power *= 2u;
    CHECK_EQ_U64(test, power, BOUND_STEP_BYTES);
    CHECK_EQ_U64(test, outside_system.step_bytes, power);
}

static void t_the_inbox_holds_the_largest_input_record(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK(test, evplan_largest_input(&bench.plan, OUTSIDE_BENCH_OUTSIDE) <= outside_system.inbox_bytes);
}

CTEST_SUITE("outside_bounds",
            {"the_tick_bounds_are_pinned", t_the_tick_bounds_are_pinned},
            {"the_answer_bounds_are_pinned", t_the_answer_bounds_are_pinned},
            {"the_blob_notice_bounds_are_pinned", t_the_blob_notice_bounds_are_pinned},
            {"the_start_and_refusal_bounds_are_pinned", t_the_start_and_refusal_bounds_are_pinned},
            {"the_routed_bounds_of_the_foreign_kinds_are_pinned", t_the_routed_bounds_of_the_foreign_kinds_are_pinned},
            {"the_tick_of_d1_is_the_largest_bound", t_the_tick_of_d1_is_the_largest_bound},
            {"the_bound_with_a_refusal_is_below_step_bytes", t_the_bound_with_a_refusal_is_below_step_bytes},
            {"the_power_of_two_above_the_bound_is_one_mebibyte", t_the_power_of_two_above_the_bound_is_one_mebibyte},
            {"the_inbox_holds_the_largest_input_record", t_the_inbox_holds_the_largest_input_record})
