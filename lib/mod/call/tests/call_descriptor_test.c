#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

enum { REQUEST_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, ASKED_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1 };

static const ev_entry *request_entry(uint16_t number) {
    static const ev_entry *const entries[CALL_UNWRAP_COUNT] = {
        &call_request_1_entry,  &call_request_2_entry,  &call_request_3_entry,  &call_request_4_entry,
        &call_request_5_entry,  &call_request_6_entry,  &call_request_7_entry,  &call_request_8_entry,
        &call_request_9_entry,  &call_request_10_entry, &call_request_11_entry, &call_request_12_entry,
        &call_request_13_entry, &call_request_14_entry, &call_request_15_entry, &call_request_16_entry,
    };
    return entries[number - 1];
}

static void t_sixteen_descriptors_are_named_call_unwrap_n(ctest_t *test) {
    char name[EV_MAX_NAME_BYTES + 1];
    for (uint16_t number = 1; number <= CALL_UNWRAP_COUNT; number++) {
        const ev_module *module = call_bench_module(number);
        CHECK(test, module != NULL);
        if (module == NULL) return;
        (void)snprintf(name, sizeof name, "call.unwrap_%u", (unsigned)number);
        CHECK_EQ_STR(test, module->name, name);
    }
}

static void t_the_sixteen_descriptors_are_distinct_objects(ctest_t *test) {
    for (uint16_t first = 1; first <= CALL_UNWRAP_COUNT; first++) {
        for (uint16_t second = first + 1; second <= CALL_UNWRAP_COUNT; second++) {
            CHECK(test, call_bench_module(first) != call_bench_module(second));
        }
    }
    CHECK(test, call_bench_module(0) == NULL && call_bench_module(CALL_UNWRAP_COUNT + 1) == NULL);
}

static void t_slot_zero_is_the_request_of_the_number_and_slot_one_is_asked(ctest_t *test) {
    for (uint16_t number = 1; number <= CALL_UNWRAP_COUNT; number++) {
        const ev_module *module = call_bench_module(number);
        CHECK_EQ_U64(test, module->slot_count, 2);
        CHECK(test, module->slots[0] == request_entry(number));
        CHECK(test, module->slots[1] == &call_asked_entry);
    }
}

static void t_each_descriptor_has_one_handler_for_its_own_request_slot(ctest_t *test) {
    for (uint16_t number = 1; number <= CALL_UNWRAP_COUNT; number++) {
        const ev_module *module = call_bench_module(number);
        CHECK_EQ_U64(test, module->handler_count, 1);
        CHECK_EQ_U64(test, module->handlers[0].kind, REQUEST_SLOT);
        CHECK(test, module->handlers[0].entry == request_entry(number));
        CHECK_EQ_U64(test, module->handlers[0].least, CALL_REQUEST_BYTES);
        CHECK(test, module->handlers[0].handle != NULL);
    }
}

static void t_the_handler_emits_asked_at_most_once(ctest_t *test) {
    for (uint16_t number = 1; number <= CALL_UNWRAP_COUNT; number++) {
        const ev_handler *row = &call_bench_module(number)->handlers[0];
        CHECK_EQ_U64(test, row->emit_count, 1);
        CHECK_EQ_U64(test, row->emits[0].kind, ASKED_SLOT);
        CHECK_EQ_U64(test, row->emits[0].most, 1);
        CHECK(test, row->emits[0].entry == &call_asked_entry);
    }
}

static void check_one_request_row(ctest_t *test, const ev_module *module, uint16_t number) {
    CHECK_EQ_U64(test, module->handler_count, 1);
    CHECK_EQ_U64(test, module->handlers[0].kind, REQUEST_SLOT);
    CHECK(test, module->handlers[0].entry == request_entry(number));
    CHECK_EQ_U64(test, module->handlers[0].least, sizeof(call_request));
    CHECK_EQ_U64(test, module->handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, module->handlers[0].emits[0].kind, ASKED_SLOT);
    CHECK_EQ_U64(test, module->handlers[0].emits[0].most, 1);
}

static void check_one_start_selector(ctest_t *test, const ev_module *module) {
    CHECK_EQ_U64(test, module->selector_count, 1);
    CHECK_EQ_STR(test, module->selectors[0].name, "call.starts");
    CHECK_EQ_U64(test, module->selectors[0].fold_count, 1);
    CHECK_EQ_U64(test, module->selectors[0].folds[0].kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, module->read_count, 1);
    CHECK_EQ_U64(test, module->slot_count, 2);
    CHECK_EQ_U64(test, module->state_bytes, sizeof(call_state));
    CHECK_EQ_U64(test, module->scratch_bytes, 0);
}

static void t_descriptors_one_to_sixteen_differ_only_in_name_and_request_entry(ctest_t *test) {
    for (uint16_t number = 1; number <= CALL_UNWRAP_COUNT; number++) {
        const ev_module *module = call_bench_module(number);
        check_one_request_row(test, module, number);
        check_one_start_selector(test, module);
        CHECK(test, module->slots[1] == &call_asked_entry);
        CHECK(test, module->handlers[0].emits[0].entry == &call_asked_entry);
    }
}

static void t_one_selector_folds_only_the_start_and_is_read(ctest_t *test) {
    for (uint16_t number = 1; number <= CALL_UNWRAP_COUNT; number++) {
        const ev_module *module = call_bench_module(number);
        CHECK_EQ_U64(test, module->selector_count, 1);
        CHECK_EQ_STR(test, module->selectors[0].name, "call.starts");
        CHECK_EQ_U64(test, module->selectors[0].fold_count, 1);
        CHECK_EQ_U64(test, module->selectors[0].folds[0].kind, EV_KIND_STARTED);
        CHECK(test, module->selectors[0].folds[0].entry == &ev_rt_started_entry);
        CHECK_EQ_U64(test, module->read_count, 1);
        CHECK_EQ_STR(test, module->reads[0].selector, "call.starts");
    }
}

static void t_state_is_one_start_and_there_is_no_scratch(ctest_t *test) {
    for (uint16_t number = 1; number <= CALL_UNWRAP_COUNT; number++) {
        const ev_module *module = call_bench_module(number);
        CHECK_EQ_U64(test, module->state_bytes, sizeof(call_state));
        CHECK_EQ_U64(test, sizeof(call_state), sizeof(uint64_t));
        CHECK_EQ_U64(test, module->selectors[0].bytes, sizeof(call_starts));
        CHECK_EQ_U64(test, module->scratch_bytes, 0);
    }
}

CTEST_SUITE("call_descriptor",
            {"sixteen_descriptors_are_named_call_unwrap_n", t_sixteen_descriptors_are_named_call_unwrap_n},
            {"the_sixteen_descriptors_are_distinct_objects", t_the_sixteen_descriptors_are_distinct_objects},
            {"slot_zero_is_the_request_of_the_number_and_slot_one_is_asked",
             t_slot_zero_is_the_request_of_the_number_and_slot_one_is_asked},
            {"each_descriptor_has_one_handler_for_its_own_request_slot",
             t_each_descriptor_has_one_handler_for_its_own_request_slot},
            {"the_handler_emits_asked_at_most_once", t_the_handler_emits_asked_at_most_once},
            {"descriptors_one_to_sixteen_differ_only_in_name_and_request_entry",
             t_descriptors_one_to_sixteen_differ_only_in_name_and_request_entry},
            {"one_selector_folds_only_the_start_and_is_read", t_one_selector_folds_only_the_start_and_is_read},
            {"state_is_one_start_and_there_is_no_scratch", t_state_is_one_start_and_there_is_no_scratch})
