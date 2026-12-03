#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

enum { START = 9, ARGUMENTS = 3, ANY = 0xFFFF };

static const uint16_t systems_probe[] = {0, 1, 2, 15, 16, 17, 255, ANY};
static const uint16_t slots_probe[] = {0, 1, 2, 4, 5, 6, 255, ANY};

static evtest_rc deliver(uint16_t system, uint16_t slot, bool stored) {
    call_request request = call_bench_envelope(system, slot, START);
    request.args_bytes = ARGUMENTS;
    return stored ? call_bench_send_stored(&request, "abc", ARGUMENTS) : call_bench_send(&request, "abc", ARGUMENTS);
}

static bool unwrapped(uint16_t system, uint16_t slot) {
    call_request request = call_bench_envelope(system, slot, START);
    request.args_bytes = ARGUMENTS;
    return call_bench_is_asked(&request, "abc", ARGUMENTS);
}

static bool place_answers_only_its_own(uint16_t system, uint16_t slot, uint16_t own_system, uint16_t own_scope) {
    bool own = system == own_system && slot == own_scope;
    if (deliver(system, slot, true) != EVTEST_OK) return false;
    return own ? unwrapped(system, slot) : call_bench_silent();
}

static bool open_place(uint16_t number, uint16_t system, uint16_t scope) {
    return call_bench_open(number, system, scope) && call_bench_fold_started(START) == EVTEST_OK;
}

static void check_probe(ctest_t *test, uint16_t system, uint16_t scope) {
    for (size_t first = 0; first < sizeof systems_probe / sizeof systems_probe[0]; first++) {
        for (size_t second = 0; second < sizeof slots_probe / sizeof slots_probe[0]; second++) {
            CHECK(test, place_answers_only_its_own(systems_probe[first], slots_probe[second], system, scope));
        }
    }
}

static void check_numbers(ctest_t *test, uint16_t first, uint16_t last) {
    for (uint16_t number = first; number <= last; number++) {
        for (uint16_t system = 1; system <= CALL_SYSTEM_MAX; system++) {
            for (uint16_t scope = 1; scope <= CALL_SLOT_MAX; scope++) {
                CHECK(test, open_place(number, system, scope));
                check_probe(test, system, scope);
                CHECK(test, place_answers_only_its_own(system, scope, system, scope));
            }
        }
    }
}

static void t_numbers_1_to_4_unwrap_only_their_own_address(ctest_t *test) {
    check_numbers(test, 1, 4);
}

static void t_numbers_5_to_8_unwrap_only_their_own_address(ctest_t *test) {
    check_numbers(test, 5, 8);
}

static void t_numbers_9_to_12_unwrap_only_their_own_address(ctest_t *test) {
    check_numbers(test, 9, 12);
}

static void t_numbers_13_to_16_unwrap_only_their_own_address(ctest_t *test) {
    CHECK_EQ_I64(test, CALL_UNWRAP_COUNT, 16);
    check_numbers(test, 13, CALL_UNWRAP_COUNT);
}

static void t_the_own_address_is_unwrapped_fresh_and_stored(ctest_t *test) {
    for (uint16_t system = 1; system <= CALL_SYSTEM_MAX; system++) {
        for (uint16_t scope = 1; scope <= CALL_SLOT_MAX; scope++) {
            CHECK(test, open_place(system, system, scope));
            CHECK_EQ_I64(test, deliver(system, scope, false), EVTEST_OK);
            CHECK(test, unwrapped(system, scope));
            CHECK_EQ_I64(test, deliver(system, scope, true), EVTEST_OK);
            CHECK(test, unwrapped(system, scope));
        }
    }
}

static void t_every_system_and_slot_value_against_one_place(ctest_t *test) {
    CHECK(test, open_place(5, 5, 3));
    for (uint16_t system = 0; system <= CALL_SYSTEM_MAX + 2; system++) {
        for (uint16_t slot = 0; slot <= CALL_SLOT_MAX + 2; slot++) {
            CHECK(test, place_answers_only_its_own(system, slot, 5, 3));
        }
    }
}

static void t_an_envelope_for_another_system_produces_nothing(ctest_t *test) {
    for (uint16_t system = 1; system <= CALL_SYSTEM_MAX; system++) {
        CHECK(test, open_place(system, system, 2));
        CHECK_EQ_I64(test, deliver((uint16_t)(system % CALL_SYSTEM_MAX + 1), 2, false), EVTEST_OK);
        CHECK(test, call_bench_silent());
    }
}

static void t_an_envelope_for_another_base_in_the_same_system_produces_nothing(ctest_t *test) {
    for (uint16_t scope = 1; scope <= CALL_SLOT_MAX; scope++) {
        CHECK(test, open_place(4, 4, scope));
        CHECK_EQ_I64(test, deliver(4, (uint16_t)(scope % CALL_SLOT_MAX + 1), false), EVTEST_OK);
        CHECK(test, call_bench_silent());
    }
}

static void t_an_envelope_for_address_zero_produces_nothing(ctest_t *test) {
    CHECK(test, open_place(1, 1, 1));
    CHECK_EQ_I64(test, deliver(0, 0, true), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, deliver(0, 1, true), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, deliver(1, 0, true), EVTEST_OK);
    CHECK(test, call_bench_silent());
}

static void t_out_of_range_addresses_are_ignored_not_wrapped(ctest_t *test) {
    CHECK(test, open_place(16, 16, 5));
    CHECK_EQ_I64(test, deliver(17, 5, true), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, deliver(16, 6, true), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, deliver(ANY, 5, true), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, deliver(16, ANY, true), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, deliver(16, 5, true), EVTEST_OK);
    CHECK(test, unwrapped(16, 5));
}

static void t_a_slot_that_scales_to_the_base_by_wrap_is_not_the_base(ctest_t *test) {
    CHECK(test, open_place(1, 1, 1));
    for (uint32_t slot = 17; slot < 65536; slot += 16) {
        CHECK_EQ_I64(test, deliver(1, (uint16_t)slot, true), EVTEST_OK);
        CHECK(test, call_bench_silent());
    }
}

static void t_a_dropped_envelope_changes_no_state(ctest_t *test) {
    uint64_t before;
    CHECK(test, open_place(2, 2, 3));
    before = call_bench_starts();
    CHECK_EQ_I64(test, deliver(3, 3, true), EVTEST_OK);
    CHECK_EQ_I64(test, deliver(2, 2, true), EVTEST_OK);
    CHECK_EQ_I64(test, deliver(0, 0, true), EVTEST_OK);
    CHECK_EQ_U64(test, call_bench_starts(), before);
    CHECK_EQ_U64(test, before, START);
}

static void t_two_systems_that_both_use_slot_one_each_take_only_their_own(ctest_t *test) {
    CHECK(test, open_place(1, 1, 1));
    CHECK_EQ_I64(test, deliver(2, 1, false), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, deliver(1, 1, false), EVTEST_OK);
    CHECK(test, unwrapped(1, 1));
    CHECK(test, open_place(2, 2, 1));
    CHECK_EQ_I64(test, deliver(1, 1, false), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, deliver(2, 1, false), EVTEST_OK);
    CHECK(test, unwrapped(2, 1));
}

CTEST_SUITE("call_address",
            {"numbers_1_to_4_unwrap_only_their_own_address", t_numbers_1_to_4_unwrap_only_their_own_address},
            {"numbers_5_to_8_unwrap_only_their_own_address", t_numbers_5_to_8_unwrap_only_their_own_address},
            {"numbers_9_to_12_unwrap_only_their_own_address", t_numbers_9_to_12_unwrap_only_their_own_address},
            {"numbers_13_to_16_unwrap_only_their_own_address", t_numbers_13_to_16_unwrap_only_their_own_address},
            {"the_own_address_is_unwrapped_fresh_and_stored", t_the_own_address_is_unwrapped_fresh_and_stored},
            {"every_system_and_slot_value_against_one_place", t_every_system_and_slot_value_against_one_place},
            {"an_envelope_for_another_system_produces_nothing", t_an_envelope_for_another_system_produces_nothing},
            {"an_envelope_for_another_base_in_the_same_system_produces_nothing",
             t_an_envelope_for_another_base_in_the_same_system_produces_nothing},
            {"an_envelope_for_address_zero_produces_nothing", t_an_envelope_for_address_zero_produces_nothing},
            {"out_of_range_addresses_are_ignored_not_wrapped", t_out_of_range_addresses_are_ignored_not_wrapped},
            {"a_slot_that_scales_to_the_base_by_wrap_is_not_the_base",
             t_a_slot_that_scales_to_the_base_by_wrap_is_not_the_base},
            {"a_dropped_envelope_changes_no_state", t_a_dropped_envelope_changes_no_state},
            {"two_systems_that_both_use_slot_one_each_take_only_their_own",
             t_two_systems_that_both_use_slot_one_each_take_only_their_own})
