#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/catalog/tests/invoices_kit.h"

static void t_the_baseline_of_every_entry_is_valid(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        invoices_kit_payload payload;
        const ev_entry *entry = invoices_kit_own_entry(index);
        invoices_kit_baseline(entry, &payload);
        CHECK_EQ_I64(test, invoices_kit_judge(entry, &payload), EVCAT_VALID);
        CHECK(test, invoices_kit_model_valid(entry, payload.bytes, payload.length));
    }
}

static void t_a_nonzero_reserved_byte_is_refused_in_every_entry(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        const ev_entry *entry = invoices_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            invoices_kit_payload payload;
            if (entry->fields[field].role != EV_RESERVED) continue;
            invoices_kit_baseline(entry, &payload);
            payload.bytes[entry->fields[field].offset] = 1;
            CHECK_EQ_I64(test, invoices_kit_judge(entry, &payload), EVCAT_NOT_ZERO);
        }
    }
}

static void t_a_tail_longer_than_its_parts_or_records_is_refused(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        invoices_kit_payload payload;
        const ev_entry *entry = invoices_kit_own_entry(index);
        if (entry->tail == EV_TAIL_NONE) continue;
        invoices_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, invoices_kit_judge(entry, &payload), EVCAT_TAIL_MISMATCH);
    }
}

static void t_a_payload_shorter_than_its_fixed_part_is_short(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        invoices_kit_payload payload;
        const ev_entry *entry = invoices_kit_own_entry(index);
        invoices_kit_baseline(entry, &payload);
        payload.length = entry->fixed_bytes - 1;
        CHECK_EQ_I64(test, invoices_kit_judge(entry, &payload), EVCAT_SHORT);
    }
}

static void t_an_entry_without_a_tail_refuses_one_byte_more(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        invoices_kit_payload payload;
        const ev_entry *entry = invoices_kit_own_entry(index);
        if (entry->tail != EV_TAIL_NONE) continue;
        invoices_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, invoices_kit_judge(entry, &payload), EVCAT_LONG);
    }
}

static void t_every_bounded_field_takes_its_edges_and_refuses_one_past(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        const ev_entry *entry = invoices_kit_own_entry(index);
        CHECK_EQ_I64(test, invoices_kit_edges(entry), 0);
    }
}

static void t_no_entry_has_a_record_tail(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        CHECK(test, invoices_kit_own_entry(index)->tail != EV_TAIL_RECORDS);
    }
}

static void t_only_the_text_entries_have_a_tail(ctest_t *test) {
    uint16_t texts = 0;
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        if (invoices_kit_own_entry(index)->tail == EV_TAIL_TEXT) texts++;
    }
    CHECK_EQ_U64(test, texts, 14);
}

static void t_the_model_agrees_with_the_checks_on_the_edges(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        const ev_entry *entry = invoices_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            invoices_kit_payload payload;
            if (!entry->fields[field].bounded || entry->fields[field].role != EV_PLAIN) continue;
            invoices_kit_baseline(entry, &payload);
            invoices_kit_set(&payload, entry, field, entry->fields[field].high);
            CHECK_EQ_I64(test, invoices_kit_judge(entry, &payload) == EVCAT_VALID,
                         invoices_kit_model_valid(entry, payload.bytes, payload.length));
        }
    }
}

CTEST_SUITE("invoices_values",
            {"the_baseline_of_every_entry_is_valid", t_the_baseline_of_every_entry_is_valid},
            {"a_nonzero_reserved_byte_is_refused_in_every_entry", t_a_nonzero_reserved_byte_is_refused_in_every_entry},
            {"a_tail_longer_than_its_parts_or_records_is_refused",
             t_a_tail_longer_than_its_parts_or_records_is_refused},
            {"a_payload_shorter_than_its_fixed_part_is_short", t_a_payload_shorter_than_its_fixed_part_is_short},
            {"an_entry_without_a_tail_refuses_one_byte_more", t_an_entry_without_a_tail_refuses_one_byte_more},
            {"every_bounded_field_takes_its_edges_and_refuses_one_past",
             t_every_bounded_field_takes_its_edges_and_refuses_one_past},
            {"no_entry_has_a_record_tail", t_no_entry_has_a_record_tail},
            {"only_the_text_entries_have_a_tail", t_only_the_text_entries_have_a_tail},
            {"the_model_agrees_with_the_checks_on_the_edges", t_the_model_agrees_with_the_checks_on_the_edges})
