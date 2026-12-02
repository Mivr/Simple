#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"

static void t_tick_rows_equal_the_struct(ctest_t *test) {
    const ev_field *rows = clock_tick_entry.fields;
    CHECK_EQ_U64(test, clock_tick_entry.field_count, 2);
    CHECK_EQ_STR(test, rows[0].name, "missed");
    CHECK_EQ_I64(test, rows[0].scalar, EV_U32);
    CHECK_EQ_I64(test, rows[0].role, EV_PLAIN);
    CHECK_EQ_U64(test, rows[0].offset, offsetof(clock_tick, missed));
    CHECK_EQ_U64(test, rows[0].count, 1);
    CHECK_EQ_I64(test, rows[0].bounded, 0);
    CHECK_EQ_STR(test, rows[1].name, "reserved");
    CHECK_EQ_I64(test, rows[1].scalar, EV_U32);
    CHECK_EQ_I64(test, rows[1].role, EV_RESERVED);
    CHECK_EQ_U64(test, rows[1].offset, offsetof(clock_tick, reserved));
    CHECK_EQ_U64(test, rows[1].count, 1);
    CHECK_EQ_I64(test, rows[1].bounded, 0);
}

static void t_tick_fields_sit_at_their_planned_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(clock_tick, missed), 0);
    CHECK_EQ_U64(test, offsetof(clock_tick, reserved), 4);
    CHECK_EQ_U64(test, sizeof(((clock_tick *)0)->missed), 4);
    CHECK_EQ_U64(test, sizeof(((clock_tick *)0)->reserved), 4);
}

static void t_tick_entry_carries_its_fixed_size_tail_border_and_use(ctest_t *test) {
    CHECK_EQ_STR(test, clock_tick_entry.name, "clock.tick");
    CHECK_EQ_I64(test, clock_tick_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, clock_tick_entry.use, EV_CONSUMED);
    CHECK_EQ_U64(test, clock_tick_entry.fixed_bytes, 8);
    CHECK_EQ_I64(test, clock_tick_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, clock_tick_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, clock_tick_entry.tail_record_bytes, 0);
    CHECK_EQ_U64(test, clock_tick_entry.tail_field_count, 0);
}

static void t_tick_fixed_size_and_maximum_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(clock_tick), 8);
    CHECK_EQ_U64(test, CLOCK_TICK_BYTES, 8);
    CHECK_EQ_U64(test, evcat_payload_max(&clock_tick_entry), 8);
}

static void t_tick_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&clock_tick_entry, &report), EVCAT_OK);
}

CTEST_SUITE("clock_rows",
            {"tick_rows_equal_the_struct", t_tick_rows_equal_the_struct},
            {"tick_fields_sit_at_their_planned_offsets", t_tick_fields_sit_at_their_planned_offsets},
            {"tick_entry_carries_its_fixed_size_tail_border_and_use", t_tick_entry_carries_its_fixed_size_tail_border_and_use},
            {"tick_fixed_size_and_maximum_equal_the_plan", t_tick_fixed_size_and_maximum_equal_the_plan},
            {"tick_passes_the_layout_rules", t_tick_passes_the_layout_rules})
