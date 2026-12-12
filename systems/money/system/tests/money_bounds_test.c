#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/system/money_system.h"
#include "systems/money/system/tests/money_bench.h"

enum {
    MONEY_TICK_BOUND = 263032,
    POS_TICK_BOUND = 263032,
    BANK_TICK_BOUND = 263200,
    INVOICES_TICK_BOUND = 263200,
    BOOKS_TICK_BOUND = 263368,
    STARTED_BOUND = 1315120,
    REFUSED_BOUND = 888,
    REQUEST_BOUND = 3882496,
    LARGEST_BOUND = REQUEST_BOUND,
    BOUND_STEP_BYTES = 4194304
};

typedef struct routed_bound {
    uint16_t kind;
    uint64_t bound;
} routed_bound;

static const routed_bound foreign_bounds[] = {
    {MONEY_FOREIGN_CALL_REQUEST_2, REQUEST_BOUND},
    {MONEY_FOREIGN_ENDPOINTS_VERDICT, 112},
    {MONEY_FOREIGN_CALENDAR_EVENT_SET, 160},
    {MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 144},
    {MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, 144},
    {MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, 136},
    {MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, 152},
    {MONEY_FOREIGN_PEOPLE_ADDED, 200},
    {MONEY_FOREIGN_PEOPLE_NAMED, 136},
    {MONEY_FOREIGN_PEOPLE_EMAIL_SET, 136},
    {MONEY_FOREIGN_PEOPLE_REMOVED, 72},
    {MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, 152},
    {MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, 216},
    {MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, 152},
    {MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, 144},
    {MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, 168},
    {MONEY_FOREIGN_NOTIFY_OPENED, 352},
    {MONEY_FOREIGN_NOTIFY_REJECTED, 312},
};

static const routed_bound mirror_bounds[] = {
    {POS_PUT_ITEM, 776},
    {POS_PUT_ITEM_NAME, 312},
    {POS_PUT_GROUP, 440},
    {POS_PULL_COMPLETE, 520},
    {POS_PUT_CATEGORY, 784},
    {POS_PUT_CATEGORY_NAME, 440},
    {POS_CATEGORIES_COMPLETE, 520},
    {POS_CHANGE_DONE, 344},
    {POS_CHANGE_REFUSED, 328},
    {POS_CATEGORY_DONE, 344},
    {POS_CATEGORY_REFUSED, 328},
    {MONEY_SALES_PUT_RECEIPT, 1600},
    {MONEY_SALES_PUT_TAKEN_UP_TO, 28576},
    {BANK_CARDPAY_PUT_SALE, 392},
    {BANK_CARDPAY_PUT_TAKEN_UP_TO, 312},
    {BANK_WALLET_PUT_BALANCE, 280},
    {BANK_WALLET_PUT_BENEFICIARY, 1168},
    {BANK_WALLET_PUT_BENEFICIARY_NAME, 328},
    {BANK_WALLET_PUT_TXN, 328},
};

static money_bench bench;

static bool build_strict(void) {
    money_bench_describe(&bench);
    return money_bench_build(&bench, EVWIRE_STRICT) == EVPLAN_OK;
}

static uint64_t bound_of(uint16_t kind, bool routed) {
    return evplan_step_bound(&bench.plan, MONEY_BENCH_MONEY, kind, routed);
}

static void check_routed(ctest_t *test, const routed_bound *rows, uint16_t count) {
    CHECK(test, build_strict());
    for (uint16_t index = 0; index < count; index++) CHECK_EQ_U64(test, bound_of(rows[index].kind, true), rows[index].bound);
}

static void t_the_tick_bounds_are_pinned(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, bound_of(MONEY_CLOCK_TICK, false), MONEY_TICK_BOUND);
    CHECK_EQ_U64(test, bound_of(POS_CLOCK_TICK, false), POS_TICK_BOUND);
    CHECK_EQ_U64(test, bound_of(BANK_CLOCK_TICK, false), BANK_TICK_BOUND);
    CHECK_EQ_U64(test, bound_of(INVOICES_CLOCK_TICK, false), INVOICES_TICK_BOUND);
    CHECK_EQ_U64(test, bound_of(BOOKS_CLOCK_TICK, false), BOOKS_TICK_BOUND);
}

static void t_the_start_and_refusal_bounds_are_pinned(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, bound_of(EV_KIND_STARTED, false), STARTED_BOUND);
    CHECK_EQ_U64(test, bound_of(EV_KIND_STEP_REFUSED, true), REFUSED_BOUND);
}

static void t_the_routed_bounds_of_the_foreign_kinds_are_pinned(ctest_t *test) {
    check_routed(test, foreign_bounds, sizeof foreign_bounds / sizeof foreign_bounds[0]);
}

static void t_the_routed_bounds_of_the_mirror_inputs_are_pinned(ctest_t *test) {
    check_routed(test, mirror_bounds, sizeof mirror_bounds / sizeof mirror_bounds[0]);
}

static void t_notify_raise_is_emitted_and_takes_no_step_of_its_own(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, bound_of(MONEY_FOREIGN_NOTIFY_RAISE, true), 0);
}

static uint64_t largest_of(const routed_bound *rows, uint16_t count, uint64_t largest) {
    for (uint16_t index = 0; index < count; index++) {
        uint64_t routed = bound_of(rows[index].kind, true);
        if (routed > largest) largest = routed;
    }
    return largest;
}

static uint64_t largest_bound(void) {
    uint64_t largest = bound_of(EV_KIND_STARTED, false);
    for (uint16_t index = 0; index < money_system.input_count; index++) {
        uint64_t input = bound_of(money_system.inputs[index].kind, false);
        if (input > largest) largest = input;
    }
    largest = largest_of(foreign_bounds, sizeof foreign_bounds / sizeof foreign_bounds[0], largest);
    return largest_of(mirror_bounds, sizeof mirror_bounds / sizeof mirror_bounds[0], largest);
}

static void t_the_routed_call_request_is_the_largest_bound(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, largest_bound(), LARGEST_BOUND);
}

static void t_the_bound_with_a_refusal_is_below_step_bytes(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK(test, largest_bound() + EV_STEP_REFUSAL_BYTES <= money_system.step_bytes);
    CHECK_EQ_U64(test, evplan_step_bytes(&bench.plan, MONEY_BENCH_MONEY), money_system.step_bytes);
}

static void t_the_power_of_two_above_the_bound_is_four_mebibytes(ctest_t *test) {
    uint64_t power = 1;
    CHECK(test, build_strict());
    while (power < largest_bound() + EV_STEP_REFUSAL_BYTES) power *= 2u;
    CHECK_EQ_U64(test, power, BOUND_STEP_BYTES);
    CHECK_EQ_U64(test, money_system.step_bytes, power);
}

static void t_the_inbox_holds_the_largest_input_record(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK(test, evplan_largest_input(&bench.plan, MONEY_BENCH_MONEY) <= money_system.inbox_bytes);
}

CTEST_SUITE("money_bounds",
            {"the_tick_bounds_are_pinned", t_the_tick_bounds_are_pinned},
            {"the_start_and_refusal_bounds_are_pinned", t_the_start_and_refusal_bounds_are_pinned},
            {"the_routed_bounds_of_the_foreign_kinds_are_pinned", t_the_routed_bounds_of_the_foreign_kinds_are_pinned},
            {"the_routed_bounds_of_the_mirror_inputs_are_pinned", t_the_routed_bounds_of_the_mirror_inputs_are_pinned},
            {"notify_raise_is_emitted_and_takes_no_step_of_its_own", t_notify_raise_is_emitted_and_takes_no_step_of_its_own},
            {"the_routed_call_request_is_the_largest_bound", t_the_routed_call_request_is_the_largest_bound},
            {"the_bound_with_a_refusal_is_below_step_bytes", t_the_bound_with_a_refusal_is_below_step_bytes},
            {"the_power_of_two_above_the_bound_is_four_mebibytes", t_the_power_of_two_above_the_bound_is_four_mebibytes},
            {"the_inbox_holds_the_largest_input_record", t_the_inbox_holds_the_largest_input_record})
