#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/catalog/tests/books_kit.h"

static void t_the_baseline_of_every_entry_is_valid(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        books_kit_payload payload;
        const ev_entry *entry = books_kit_own_entry(index);
        books_kit_baseline(entry, &payload);
        CHECK_EQ_I64(test, books_kit_judge(entry, &payload), EVCAT_VALID);
        CHECK(test, books_kit_model_valid(entry, payload.bytes, payload.length));
    }
}

static void t_a_nonzero_reserved_byte_is_refused_in_every_entry(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        const ev_entry *entry = books_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            books_kit_payload payload;
            if (entry->fields[field].role != EV_RESERVED) continue;
            books_kit_baseline(entry, &payload);
            payload.bytes[entry->fields[field].offset] = 1;
            CHECK_EQ_I64(test, books_kit_judge(entry, &payload), EVCAT_NOT_ZERO);
        }
    }
}

static void with_one_record(const ev_entry *entry, books_kit_payload *payload) {
    books_kit_baseline(entry, payload);
    for (uint16_t field = 0; field < entry->field_count; field++) {
        if (entry->fields[field].role == EV_TAIL_COUNT && payload->length == entry->fixed_bytes) {
            books_kit_set(payload, entry, field, 1);
        }
    }
}

static void t_a_nonzero_reserved_byte_of_a_record_is_refused(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        const ev_entry *entry = books_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->tail_field_count; field++) {
            books_kit_payload payload;
            if (entry->tail_fields[field].role != EV_RESERVED) continue;
            with_one_record(entry, &payload);
            CHECK(test, payload.length > entry->fixed_bytes);
            payload.bytes[entry->fixed_bytes + entry->tail_fields[field].offset] = 1;
            CHECK_EQ_I64(test, books_kit_judge(entry, &payload), EVCAT_NOT_ZERO);
        }
    }
}

static void t_a_tail_longer_than_its_parts_or_records_is_refused(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        books_kit_payload payload;
        const ev_entry *entry = books_kit_own_entry(index);
        if (entry->tail == EV_TAIL_NONE) continue;
        books_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, books_kit_judge(entry, &payload), EVCAT_TAIL_MISMATCH);
    }
}

static void t_a_payload_shorter_than_its_fixed_part_is_short(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        books_kit_payload payload;
        const ev_entry *entry = books_kit_own_entry(index);
        books_kit_baseline(entry, &payload);
        payload.length = entry->fixed_bytes - 1;
        CHECK_EQ_I64(test, books_kit_judge(entry, &payload), EVCAT_SHORT);
    }
}

static void t_an_entry_without_a_tail_refuses_one_byte_more(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        books_kit_payload payload;
        const ev_entry *entry = books_kit_own_entry(index);
        if (entry->tail != EV_TAIL_NONE) continue;
        books_kit_baseline(entry, &payload);
        payload.length += 1;
        CHECK_EQ_I64(test, books_kit_judge(entry, &payload), EVCAT_LONG);
    }
}

static void t_every_bounded_field_takes_its_edges_and_refuses_one_past(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        const ev_entry *entry = books_kit_own_entry(index);
        CHECK_EQ_I64(test, books_kit_edges(entry), 0);
    }
}

static void t_every_bounded_record_field_takes_its_edges_and_refuses_one_past(ctest_t *test) {
    CHECK_EQ_I64(test, books_kit_record_edges(&books_submit_lines_entry), 0);
    CHECK_EQ_I64(test, books_kit_record_edges(&books_match_entry), 0);
    CHECK_EQ_I64(test, books_kit_record_edges(&books_answered_batch_entry), 0);
}

static void t_only_the_three_record_entries_have_records(ctest_t *test) {
    uint16_t records = 0;
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        if (books_kit_own_entry(index)->tail == EV_TAIL_RECORDS) records++;
    }
    CHECK_EQ_U64(test, records, 3);
}

static void t_the_model_agrees_with_the_checks_on_the_edges(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        const ev_entry *entry = books_kit_own_entry(index);
        for (uint16_t field = 0; field < entry->field_count; field++) {
            books_kit_payload payload;
            if (!entry->fields[field].bounded || entry->fields[field].role != EV_PLAIN) continue;
            books_kit_baseline(entry, &payload);
            books_kit_set(&payload, entry, field, entry->fields[field].high);
            CHECK_EQ_I64(test, books_kit_judge(entry, &payload) == EVCAT_VALID,
                         books_kit_model_valid(entry, payload.bytes, payload.length));
        }
    }
}

CTEST_SUITE("books_values",
            {"the_baseline_of_every_entry_is_valid", t_the_baseline_of_every_entry_is_valid},
            {"a_nonzero_reserved_byte_is_refused_in_every_entry", t_a_nonzero_reserved_byte_is_refused_in_every_entry},
            {"a_nonzero_reserved_byte_of_a_record_is_refused", t_a_nonzero_reserved_byte_of_a_record_is_refused},
            {"a_tail_longer_than_its_parts_or_records_is_refused",
             t_a_tail_longer_than_its_parts_or_records_is_refused},
            {"a_payload_shorter_than_its_fixed_part_is_short", t_a_payload_shorter_than_its_fixed_part_is_short},
            {"an_entry_without_a_tail_refuses_one_byte_more", t_an_entry_without_a_tail_refuses_one_byte_more},
            {"every_bounded_field_takes_its_edges_and_refuses_one_past",
             t_every_bounded_field_takes_its_edges_and_refuses_one_past},
            {"every_bounded_record_field_takes_its_edges_and_refuses_one_past",
             t_every_bounded_record_field_takes_its_edges_and_refuses_one_past},
            {"only_the_three_record_entries_have_records", t_only_the_three_record_entries_have_records},
            {"the_model_agrees_with_the_checks_on_the_edges", t_the_model_agrees_with_the_checks_on_the_edges})
