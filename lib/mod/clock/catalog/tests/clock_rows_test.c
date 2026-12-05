#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"

static void check_plain_u32(ctest_t *test, const ev_field *row, const char *name, size_t offset) {
    CHECK_EQ_STR(test, row->name, name);
    CHECK_EQ_I64(test, row->scalar, EV_U32);
    CHECK_EQ_I64(test, row->role, EV_PLAIN);
    CHECK_EQ_U64(test, row->offset, offset);
    CHECK_EQ_U64(test, row->count, 1);
    CHECK_EQ_I64(test, row->bounded, 0);
}

static void t_the_tick_is_16_bytes_with_at_s_and_asked_s(ctest_t *test) {
    const ev_field *rows = clock_tick_entry.fields;
    CHECK_EQ_U64(test, clock_tick_entry.field_count, 4);
    check_plain_u32(test, &rows[0], "missed", offsetof(clock_tick, missed));
    check_plain_u32(test, &rows[1], "at_s", offsetof(clock_tick, at_s));
    check_plain_u32(test, &rows[2], "asked_s", offsetof(clock_tick, asked_s));
    CHECK_EQ_STR(test, rows[3].name, "reserved");
    CHECK_EQ_I64(test, rows[3].scalar, EV_U32);
    CHECK_EQ_I64(test, rows[3].role, EV_RESERVED);
    CHECK_EQ_U64(test, rows[3].offset, offsetof(clock_tick, reserved));
    CHECK_EQ_U64(test, rows[3].count, 1);
    CHECK_EQ_I64(test, rows[3].bounded, 0);
    CHECK_EQ_U64(test, sizeof(clock_tick), 16);
    CHECK_EQ_U64(test, CLOCK_TICK_BYTES, 16);
    CHECK_EQ_U64(test, clock_tick_entry.fixed_bytes, 16);
    CHECK_EQ_U64(test, evcat_payload_max(&clock_tick_entry), 16);
}

static void t_tick_fields_sit_at_their_planned_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(clock_tick, missed), 0);
    CHECK_EQ_U64(test, offsetof(clock_tick, at_s), 4);
    CHECK_EQ_U64(test, offsetof(clock_tick, asked_s), 8);
    CHECK_EQ_U64(test, offsetof(clock_tick, reserved), 12);
    CHECK_EQ_U64(test, sizeof(((clock_tick *)0)->at_s), 4);
    CHECK_EQ_U64(test, sizeof(((clock_tick *)0)->asked_s), 4);
    CHECK_EQ_U64(test, sizeof(((clock_tick *)0)->reserved), 4);
}

static void t_a_wake_has_after_s_and_from_s_and_no_range(ctest_t *test) {
    const ev_field *rows = clock_wake_entry.fields;
    CHECK_EQ_U64(test, clock_wake_entry.field_count, 2);
    check_plain_u32(test, &rows[0], "after_s", offsetof(clock_wake, after_s));
    check_plain_u32(test, &rows[1], "from_s", offsetof(clock_wake, from_s));
    CHECK_EQ_U64(test, offsetof(clock_wake, after_s), 0);
    CHECK_EQ_U64(test, offsetof(clock_wake, from_s), 4);
    CHECK_EQ_U64(test, sizeof(clock_wake), 8);
    CHECK_EQ_U64(test, CLOCK_WAKE_BYTES, 8);
    CHECK_EQ_U64(test, clock_wake_entry.fixed_bytes, 8);
    CHECK_EQ_U64(test, evcat_payload_max(&clock_wake_entry), 8);
}

static void check_bare_external(ctest_t *test, const ev_entry *entry, const char *name) {
    CHECK_EQ_STR(test, entry->name, name);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, entry->tail_max_bytes, 0);
    CHECK_EQ_U64(test, entry->tail_record_bytes, 0);
    CHECK_EQ_U64(test, entry->tail_field_count, 0);
}

static void t_tick_entry_carries_its_fixed_size_tail_border_and_use(ctest_t *test) {
    check_bare_external(test, &clock_tick_entry, "clock.tick");
}

static void t_wake_entry_is_external_consumed_and_has_no_tail(ctest_t *test) {
    check_bare_external(test, &clock_wake_entry, "clock.wake");
}

static void t_the_wake_is_the_last_entry_of_the_library_after_the_tick(ctest_t *test) {
    CHECK_EQ_U64(test, clock_library.entry_count, 2);
    CHECK(test, clock_library.entries[0] == &clock_tick_entry);
    CHECK(test, clock_library.entries[1] == &clock_wake_entry);
}

static void t_both_entries_pass_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&clock_tick_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&clock_wake_entry, &report), EVCAT_OK);
}

CTEST_SUITE("clock_rows",
            {"the_tick_is_16_bytes_with_at_s_and_asked_s", t_the_tick_is_16_bytes_with_at_s_and_asked_s},
            {"tick_fields_sit_at_their_planned_offsets", t_tick_fields_sit_at_their_planned_offsets},
            {"a_wake_has_after_s_and_from_s_and_no_range", t_a_wake_has_after_s_and_from_s_and_no_range},
            {"tick_entry_carries_its_fixed_size_tail_border_and_use", t_tick_entry_carries_its_fixed_size_tail_border_and_use},
            {"wake_entry_is_external_consumed_and_has_no_tail", t_wake_entry_is_external_consumed_and_has_no_tail},
            {"the_wake_is_the_last_entry_of_the_library_after_the_tick",
             t_the_wake_is_the_last_entry_of_the_library_after_the_tick},
            {"both_entries_pass_the_layout_rules", t_both_entries_pass_the_layout_rules})
