#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    FRAME_BYTES = 16,
    ORIGIN_FIELDS_BYTES = 16
};

static uint64_t round8(uint64_t length) {
    return (length + 7) / 8 * 8;
}

static uint64_t event_record_bytes(uint64_t length) {
    return FRAME_BYTES + EV_HEAD_BYTES + round8(length);
}

static uint64_t received_record_bytes(uint64_t length) {
    return FRAME_BYTES + ORIGIN_FIELDS_BYTES + EV_HEAD_BYTES + round8(length);
}

static uint64_t make_kind(uint64_t scope, uint64_t index) {
    return scope * EV_SCOPE_KINDS + index;
}

static void t_inbox_inputs_is_a_32_bit_field_and_its_cap_is_65536(ctest_t *test) {
    ev_system system;
    memset(&system, 0, sizeof system);
    system.inbox_inputs = EV_MAX_INBOX_INPUTS;
    CHECK_EQ_U64(test, EV_MAX_INBOX_INPUTS, 65536);
    CHECK_EQ_U64(test, system.inbox_inputs, 65536);
    CHECK_EQ_U64(test, sizeof system.inbox_inputs, sizeof(uint32_t));
    CHECK_EQ_U64(test, sizeof system.step_bytes, sizeof(uint32_t));
    CHECK_EQ_U64(test, sizeof system.inbox_bytes, sizeof(uint32_t));
}

static void t_inbox_inputs_follows_inbox_bytes_in_the_system_declaration(ctest_t *test) {
    CHECK(test, offsetof(ev_system, step_bytes) < offsetof(ev_system, inbox_bytes));
    CHECK(test, offsetof(ev_system, inbox_bytes) < offsetof(ev_system, inbox_inputs));
    CHECK_EQ_U64(test, offsetof(ev_system, inbox_inputs) - offsetof(ev_system, inbox_bytes), sizeof(uint32_t));
}

static void t_the_drain_bound_of_a_full_inbox_fits_in_64_bits(ctest_t *test) {
    uint64_t bound = (uint64_t)EV_MAX_INBOX_INPUTS * EV_MAX_STEP_BYTES;
    CHECK_EQ_U64(test, bound, 1099511627776ull);
    CHECK(test, bound > UINT32_MAX);
}

static void t_every_kind_the_scheme_can_form_is_below_no_kind(ctest_t *test) {
    uint64_t largest = 0;
    for (uint64_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        uint64_t kind = make_kind(scope, EV_MAX_ENTRIES - 1);
        CHECK(test, kind < EV_NO_KIND);
        if (kind > largest) largest = kind;
    }
    CHECK_EQ_U64(test, largest, make_kind(EV_SCOPE_FOREIGN, EV_MAX_ENTRIES - 1));
    CHECK_EQ_U64(test, largest, EV_NO_KIND - 1);
}

static void t_indices_start_at_zero_so_largest_kind_is_one_below_no_kind(ctest_t *test) {
    CHECK_EQ_U64(test, EV_MAX_ENTRIES, EV_SCOPE_KINDS - 1);
    CHECK_EQ_U64(test, make_kind(EV_SCOPE_FOREIGN, EV_SCOPE_KINDS - 1), EV_NO_KIND);
    CHECK_EQ_U64(test, make_kind(EV_SCOPE_FOREIGN, EV_SCOPE_KINDS - 2), EV_NO_KIND - 1);
}

static void t_scopes_are_ordered_and_the_slot_scope_is_never_stored(ctest_t *test) {
    CHECK_EQ_U64(test, EV_SCOPE_RUNTIME, 0);
    CHECK_EQ_U64(test, EV_SCOPE_FIRST_SUBSYSTEM, 1);
    CHECK_EQ_U64(test, EV_SCOPE_LAST_SUBSYSTEM, 5);
    CHECK_EQ_U64(test, EV_SCOPE_FOREIGN, 15);
    CHECK_EQ_U64(test, EV_SCOPE_COUNT, 16);
    CHECK_EQ_U64(test, EV_SCOPE_LIBRARY, 16);
    CHECK_EQ_U64(test, EV_SCOPE_LAST_SUBSYSTEM - EV_SCOPE_FIRST_SUBSYSTEM + 1, EV_MAX_SUBSYSTEMS);
    CHECK(test, EV_SCOPE_SLOT > EV_SCOPE_LAST_SUBSYSTEM && EV_SCOPE_SLOT < EV_SCOPE_FOREIGN);
}

static void t_an_event_record_is_48_bytes_plus_the_padded_payload(ctest_t *test) {
    CHECK_EQ_U64(test, EV_RECORD_EVENT_OVERHEAD, event_record_bytes(0));
    CHECK_EQ_U64(test, EV_RECORD_EVENT_OVERHEAD + round8(1), event_record_bytes(1));
    CHECK_EQ_U64(test, EV_RECORD_EVENT_OVERHEAD + round8(8), event_record_bytes(8));
    CHECK_EQ_U64(test, EV_RECORD_EVENT_OVERHEAD + round8(9), event_record_bytes(9));
}

static void t_a_received_record_is_64_bytes_plus_the_padded_payload(ctest_t *test) {
    CHECK_EQ_U64(test, EV_RECORD_RECEIVED_OVERHEAD, received_record_bytes(0));
    CHECK_EQ_U64(test, EV_RECORD_RECEIVED_OVERHEAD, EV_RECORD_EVENT_OVERHEAD + ORIGIN_FIELDS_BYTES);
    CHECK_EQ_U64(test, EV_RECORD_RECEIVED_OVERHEAD + round8(33), received_record_bytes(33));
}

static void t_a_refusal_record_is_80_bytes_for_a_32_byte_payload(ctest_t *test) {
    CHECK_EQ_U64(test, EV_STEP_REFUSAL_BYTES, 80);
    CHECK_EQ_U64(test, EV_STEP_REFUSAL_BYTES, event_record_bytes(sizeof(ev_step_refused)));
    CHECK_EQ_U64(test, EV_STEP_REFUSAL_BYTES, EV_RECORD_EVENT_OVERHEAD + sizeof(ev_step_refused));
}

static void t_an_inbox_entry_is_8_bytes_plus_the_padded_payload(ctest_t *test) {
    CHECK_EQ_U64(test, EV_INBOX_ENTRY_OVERHEAD, 8);
    CHECK_EQ_U64(test, EV_INBOX_ENTRY_OVERHEAD + round8(5), 16);
    CHECK(test, EV_INBOX_ENTRY_OVERHEAD < EV_RECORD_EVENT_OVERHEAD);
}

static void t_the_limits_have_their_declared_values(ctest_t *test) {
    CHECK_EQ_U64(test, EV_MAX_SYSTEMS, 16);
    CHECK_EQ_U64(test, EV_MAX_SUBSYSTEMS, 5);
    CHECK_EQ_U64(test, EV_MAX_INSTANCES, 20);
    CHECK_EQ_U64(test, EV_MAX_SHARED, 8);
    CHECK_EQ_U64(test, EV_MAX_ENTRIES, 4095);
    CHECK_EQ_U64(test, EV_MAX_LIBRARIES, 16);
    CHECK_EQ_U64(test, EV_MAX_HANDLERS, 64);
    CHECK_EQ_U64(test, EV_MAX_EMITS, 16);
    CHECK_EQ_U64(test, EV_MAX_MOST, 64);
    CHECK_EQ_U64(test, EV_MAX_READS, 16);
    CHECK_EQ_U64(test, EV_MAX_SELECTORS, 8);
    CHECK_EQ_U64(test, EV_MAX_FOLDS, 64);
    CHECK_EQ_U64(test, EV_MAX_SLOTS, 64);
    CHECK_EQ_U64(test, EV_MAX_BINDS, 64);
    CHECK_EQ_U64(test, EV_MAX_FIELDS, 64);
    CHECK_EQ_U64(test, EV_MAX_ROUTES, 256);
    CHECK_EQ_U64(test, EV_MAX_INPUTS, 256);
    CHECK_EQ_U64(test, EV_MAX_OUTLETS, 256);
    CHECK_EQ_U64(test, EV_MAX_NAME_BYTES, 47);
    CHECK_EQ_U64(test, EV_MAX_STEP_BYTES, 16777216);
    CHECK_EQ_U64(test, EV_MAX_INBOX_BYTES, 67108864);
    CHECK_EQ_U64(test, EV_MAX_STATE_BYTES, 67108864);
    CHECK_EQ_U64(test, EV_MAX_SCRATCH_BYTES, 16777216);
    CHECK_EQ_U64(test, EV_NO_INSTANCE, 0xFFFF);
}

CTEST_SUITE("evdecl_limits",
    {"inbox_inputs_is_a_32_bit_field_and_its_cap_is_65536",
     t_inbox_inputs_is_a_32_bit_field_and_its_cap_is_65536},
    {"inbox_inputs_follows_inbox_bytes_in_the_system_declaration",
     t_inbox_inputs_follows_inbox_bytes_in_the_system_declaration},
    {"the_drain_bound_of_a_full_inbox_fits_in_64_bits", t_the_drain_bound_of_a_full_inbox_fits_in_64_bits},
    {"every_kind_the_scheme_can_form_is_below_no_kind", t_every_kind_the_scheme_can_form_is_below_no_kind},
    {"indices_start_at_zero_so_largest_kind_is_one_below_no_kind",
     t_indices_start_at_zero_so_largest_kind_is_one_below_no_kind},
    {"scopes_are_ordered_and_the_slot_scope_is_never_stored",
     t_scopes_are_ordered_and_the_slot_scope_is_never_stored},
    {"an_event_record_is_48_bytes_plus_the_padded_payload", t_an_event_record_is_48_bytes_plus_the_padded_payload},
    {"a_received_record_is_64_bytes_plus_the_padded_payload", t_a_received_record_is_64_bytes_plus_the_padded_payload},
    {"a_refusal_record_is_80_bytes_for_a_32_byte_payload",
     t_a_refusal_record_is_80_bytes_for_a_32_byte_payload},
    {"an_inbox_entry_is_8_bytes_plus_the_padded_payload", t_an_inbox_entry_is_8_bytes_plus_the_padded_payload},
    {"the_limits_have_their_declared_values", t_the_limits_have_their_declared_values})
