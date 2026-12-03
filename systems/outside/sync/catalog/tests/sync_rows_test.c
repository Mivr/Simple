#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/sync/catalog/sync_catalog.h"

static const char *const call_names[] = {"call.ticket.conn", "call.ticket.person", "call.ticket.tool",
                                         "call.ticket.caller", "call.ticket.reserved", "call.starts",
                                         "call.address.system", "call.address.slot", "call.args_bytes"};
static const uint32_t call_offsets[] = {0, 8, 12, 14, 15, 16, 24, 26, 28};
static const ev_scalar call_scalars[] = {EV_U64, EV_U32, EV_U16, EV_U8, EV_U8, EV_U64, EV_U16, EV_U16, EV_U32};
static const int64_t call_lows[] = {0, 0, 0, 1, 0, 0, 1, 1, 0};
static const int64_t call_highs[] = {0, 0, 159, 3, 0, 0, 16, 5, 65472};
static const bool call_bounds[] = {false, false, true, true, false, false, true, true, true};

static void check_call_rows(ctest_t *test, const ev_entry *entry) {
    for (uint32_t index = 0; index < 9; index++) {
        const ev_field *row = &entry->fields[index];
        CHECK_EQ_STR(test, row->name, call_names[index]);
        CHECK_EQ_I64(test, row->scalar, call_scalars[index]);
        CHECK_EQ_I64(test, row->role, index == 4 ? EV_RESERVED : EV_PLAIN);
        CHECK_EQ_U64(test, row->offset, call_offsets[index]);
        CHECK_EQ_U64(test, row->count, 1);
        CHECK_EQ_I64(test, row->bounded, call_bounds[index]);
        CHECK_EQ_I64(test, row->low, call_lows[index]);
        CHECK_EQ_I64(test, row->high, call_highs[index]);
    }
}

static void check_row(ctest_t *test, const ev_entry *entry, uint16_t index, const ev_field *want) {
    const ev_field *row = &entry->fields[index];
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void t_run_wanted_rows_equal_the_struct(ctest_t *test) {
    const ev_field adapter = {.name = "adapter", .scalar = EV_U8, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = 3};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 1, .count = 7};
    CHECK_EQ_STR(test, sync_run_wanted_entry.name, "sync.run_wanted");
    CHECK_EQ_U64(test, sync_run_wanted_entry.fixed_bytes, 8);
    CHECK_EQ_U64(test, sync_run_wanted_entry.field_count, 2);
    check_row(test, &sync_run_wanted_entry, 0, &adapter);
    check_row(test, &sync_run_wanted_entry, 1, &reserved);
    CHECK_EQ_I64(test, sync_run_wanted_entry.tail, EV_TAIL_NONE);
}

static void t_run_wanted_is_external_and_consumed(ctest_t *test) {
    CHECK_EQ_I64(test, sync_run_wanted_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, sync_run_wanted_entry.use, EV_CONSUMED);
}

static void t_answered_rows_equal_the_struct(ctest_t *test) {
    const ev_field text = {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 32, .count = 1,
                           .bounded = true, .low = 0, .high = 256};
    const ev_field outcome = {.name = "outcome", .scalar = EV_U8, .offset = 34, .count = 1, .bounded = true, .low = 1, .high = 3};
    const ev_field systems = {.name = "systems", .scalar = EV_U8, .offset = 35, .count = 1, .bounded = true, .low = 0, .high = 15};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 36, .count = 1};
    CHECK_EQ_STR(test, sync_answered_entry.name, "sync.answered");
    CHECK_EQ_U64(test, sync_answered_entry.fixed_bytes, 40);
    CHECK_EQ_U64(test, sync_answered_entry.field_count, 13);
    check_call_rows(test, &sync_answered_entry);
    check_row(test, &sync_answered_entry, 9, &text);
    check_row(test, &sync_answered_entry, 10, &outcome);
    check_row(test, &sync_answered_entry, 11, &systems);
    check_row(test, &sync_answered_entry, 12, &reserved);
}

static void t_answered_is_internal_with_a_text_tail(ctest_t *test) {
    CHECK_EQ_I64(test, sync_answered_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, sync_answered_entry.use, EV_CONSUMED);
    CHECK_EQ_I64(test, sync_answered_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, sync_answered_entry.tail_max_bytes, 256);
}

static void t_the_request_borders_are_as_the_design_gives_them(ctest_t *test) {
    CHECK_EQ_U64(test, SYNC_RUN_WANTED_BYTES, sizeof(sync_run_wanted));
    CHECK_EQ_U64(test, SYNC_ANSWERED_BYTES, sizeof(sync_answered));
    CHECK_EQ_U64(test, offsetof(sync_answered, systems), 35);
}

static void t_the_adapter_numbers_are_the_subsystem_slots(ctest_t *test) {
    CHECK_EQ_U64(test, SYNC_ADAPTER_ICASH, 1);
    CHECK_EQ_U64(test, SYNC_ADAPTER_D1, 2);
    CHECK_EQ_U64(test, SYNC_ADAPTER_VIVA, 3);
}

static void t_the_system_bits_are_the_registry_order(ctest_t *test) {
    CHECK_EQ_U64(test, SYNC_SYSTEM_POS, 1);
    CHECK_EQ_U64(test, SYNC_SYSTEM_ACCESS, 2);
    CHECK_EQ_U64(test, SYNC_SYSTEM_D1, 4);
    CHECK_EQ_U64(test, SYNC_SYSTEM_VIVA, 8);
    CHECK_EQ_U64(test, SYNC_SYSTEMS_ALL, SYNC_SYSTEM_POS | SYNC_SYSTEM_ACCESS | SYNC_SYSTEM_D1 | SYNC_SYSTEM_VIVA);
}

CTEST_SUITE("sync_rows",
            {"run_wanted_rows_equal_the_struct", t_run_wanted_rows_equal_the_struct},
            {"run_wanted_is_external_and_consumed", t_run_wanted_is_external_and_consumed},
            {"answered_rows_equal_the_struct", t_answered_rows_equal_the_struct},
            {"answered_is_internal_with_a_text_tail", t_answered_is_internal_with_a_text_tail},
            {"the_request_borders_are_as_the_design_gives_them", t_the_request_borders_are_as_the_design_gives_them},
            {"the_adapter_numbers_are_the_subsystem_slots", t_the_adapter_numbers_are_the_subsystem_slots},
            {"the_system_bits_are_the_registry_order", t_the_system_bits_are_the_registry_order})
