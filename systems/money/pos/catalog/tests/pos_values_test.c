#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/catalog/tests/pos_kit.h"

static void t_the_baseline_of_every_entry_is_valid(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        pos_kit_payload payload;
        const ev_entry *entry = pos_kit_own_entry(index);
        pos_kit_baseline(entry, &payload);
        CHECK_EQ_I64(test, pos_kit_judge(entry, &payload), EVCAT_VALID);
        CHECK(test, pos_kit_model_valid(entry, payload.bytes, payload.length));
    }
}

static void t_a_nonzero_reserved_byte_is_refused_in_every_entry(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        const ev_entry *entry = pos_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            pos_kit_payload payload;
            if (entry->fields[field].role != EV_RESERVED) continue;
            pos_kit_baseline(entry, &payload);
            payload.bytes[entry->fields[field].offset] = 1;
            CHECK_EQ_I64(test, pos_kit_judge(entry, &payload), EVCAT_NOT_ZERO);
        }
    }
}

static void t_a_tail_longer_than_its_parts_is_refused(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        pos_kit_payload payload;
        const ev_entry *entry = pos_kit_own_entry(index);
        if (entry->tail == EV_TAIL_NONE) continue;
        pos_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, pos_kit_judge(entry, &payload), EVCAT_TAIL_MISMATCH);
    }
}

static void t_a_payload_shorter_than_its_fixed_part_is_short(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        pos_kit_payload payload;
        const ev_entry *entry = pos_kit_own_entry(index);
        pos_kit_baseline(entry, &payload);
        payload.length = entry->fixed_bytes - 1;
        CHECK_EQ_I64(test, pos_kit_judge(entry, &payload), EVCAT_SHORT);
    }
}

static void t_an_entry_without_a_tail_refuses_one_byte_more(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        pos_kit_payload payload;
        const ev_entry *entry = pos_kit_own_entry(index);
        if (entry->tail != EV_TAIL_NONE) continue;
        pos_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, pos_kit_judge(entry, &payload), EVCAT_LONG);
    }
}

static void t_every_bounded_field_takes_its_edges_and_refuses_one_past(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) CHECK_EQ_I64(test, pos_kit_edges(pos_kit_own_entry(index)), 0);
}

static void t_the_model_agrees_with_the_checks_on_the_edges(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        const ev_entry *entry = pos_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            pos_kit_payload payload;
            if (!entry->fields[field].bounded || entry->fields[field].role != EV_PLAIN) continue;
            pos_kit_baseline(entry, &payload);
            pos_kit_set(&payload, entry, field, entry->fields[field].high);
            CHECK_EQ_I64(test, pos_kit_judge(entry, &payload) == EVCAT_VALID,
                         pos_kit_model_valid(entry, payload.bytes, payload.length));
        }
    }
}

static void t_no_entry_has_a_tail_of_records(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        const ev_entry *entry = pos_kit_own_entry(index);
        CHECK(test, entry->tail != EV_TAIL_RECORDS);
        CHECK_EQ_U64(test, entry->tail_field_count, 0);
    }
}

CTEST_SUITE("pos_values",
            {"the_baseline_of_every_entry_is_valid", t_the_baseline_of_every_entry_is_valid},
            {"a_nonzero_reserved_byte_is_refused_in_every_entry", t_a_nonzero_reserved_byte_is_refused_in_every_entry},
            {"a_tail_longer_than_its_parts_is_refused", t_a_tail_longer_than_its_parts_is_refused},
            {"a_payload_shorter_than_its_fixed_part_is_short", t_a_payload_shorter_than_its_fixed_part_is_short},
            {"an_entry_without_a_tail_refuses_one_byte_more", t_an_entry_without_a_tail_refuses_one_byte_more},
            {"every_bounded_field_takes_its_edges_and_refuses_one_past",
             t_every_bounded_field_takes_its_edges_and_refuses_one_past},
            {"the_model_agrees_with_the_checks_on_the_edges", t_the_model_agrees_with_the_checks_on_the_edges},
            {"no_entry_has_a_tail_of_records", t_no_entry_has_a_tail_of_records})
