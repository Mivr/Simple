#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/tests/venue_resv_kit.h"

enum { NOW = 1767200000, PERSON = 2 };

static const char NOTES[] = "Window table please, one guest uses a wheelchair; a birthday cake comes at ten, "
                            "candles are ours and we leave by midnight at the latest";
static const char OTHER[] = "Window table please, one guest uses a wheelchair; a birthday cake comes at ten, "
                            "candles are ours and we stay until the bar closes tonight";

static void text_is(ctest_t *test, core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    CHECK_EQ_U64(test, text.len, length);
    if (text.len == length && length > 0) CHECK_EQ_MEM(test, text.ptr, length, expected, length);
}

static void log_part(uint8_t seed, uint8_t field, uint8_t part, const char *text) {
    uint8_t owner[16];
    resv_kit_part made = {field, part, 0, text};
    resv_kit_owner(owner, seed);
    resv_kit_part_of(OLD_RESV_TEXT_SET, 0, owner, &made);
}

static core_str_t stored(uint8_t seed, uint8_t field) {
    uint8_t owner[16];
    resv_kit_owner(owner, seed);
    return resv_view_text(resv_kit_book(), owner, field);
}

static uint8_t missing(uint8_t seed) {
    uint8_t owner[16];
    resv_view_row row;
    resv_kit_owner(owner, seed);
    if (!resv_view(resv_kit_book(), owner, &row)) return UINT8_MAX;
    return row.missing;
}

static void t_parts_after_their_record_become_its_tail(ctest_t *test) {
    int index;
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_NOTES);
    resv_kit_text(1, RESERVATIONS_FIELD_NOTES, NOTES);
    resv_kit_text(1, RESERVATIONS_FIELD_NAME, "Ana");
    CHECK(test, resv_kit_converted());
    index = kit_find(RESERVATIONS_SET, 0);
    CHECK_EQ_U64(test, resv_kit_length(index, RESERVATIONS_FIELD_NOTES), sizeof NOTES - 1u);
    CHECK_EQ_U64(test, resv_kit_length(index, RESERVATIONS_FIELD_NAME), 3);
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_TEXT_SET), 0);
    text_is(test, stored(1, RESERVATIONS_FIELD_NOTES), NOTES);
    CHECK_EQ_U64(test, missing(1), 0);
}

static void t_a_cut_sequence_maps_to_the_record_with_text_missing(ctest_t *test) {
    int index;
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NOTES);
    log_part(1, RESERVATIONS_FIELD_NOTES, 0, NOTES);
    log_part(1, RESERVATIONS_FIELD_NOTES, 1, NOTES);
    resv_kit_set(2, 0);
    CHECK(test, resv_kit_converted());
    index = kit_find(RESERVATIONS_SET, 0);
    CHECK_EQ_U64(test, resv_kit_length(index, RESERVATIONS_FIELD_NOTES), 0);
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_TEXT_SET), 0);
    CHECK_EQ_U64(test, missing(1), RESERVATIONS_TEXT_BIT_NOTES);
}

static void t_a_cut_by_another_field_keeps_the_stored_text(ctest_t *test) {
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_NOTES);
    resv_kit_text(1, RESERVATIONS_FIELD_NOTES, NOTES);
    resv_kit_text(1, RESERVATIONS_FIELD_NAME, "Ana");
    resv_kit_set(2, 0);
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_NOTES);
    log_part(1, RESERVATIONS_FIELD_NOTES, 0, OTHER);
    resv_kit_text(1, RESERVATIONS_FIELD_NAME, "Ana Lee");
    CHECK(test, resv_kit_converted());
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_SET), 3);
    text_is(test, stored(1, RESERVATIONS_FIELD_NOTES), NOTES);
    text_is(test, stored(1, RESERVATIONS_FIELD_NAME), "Ana Lee");
}

static void t_a_primed_sequence_takes_the_stored_prefix(ctest_t *test) {
    int index;
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NOTES);
    resv_kit_text(1, RESERVATIONS_FIELD_NOTES, NOTES);
    resv_kit_set(2, 0);
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NOTES);
    log_part(1, RESERVATIONS_FIELD_NOTES, 2, OTHER);
    CHECK(test, resv_kit_converted());
    index = kit_find(RESERVATIONS_SET, 0);
    index = kit_find(RESERVATIONS_SET, kit_find(RESERVATIONS_SET, index + 1) + 1);
    CHECK_EQ_U64(test, resv_kit_length(index, RESERVATIONS_FIELD_NOTES), sizeof OTHER - 1u);
    text_is(test, stored(1, RESERVATIONS_FIELD_NOTES), OTHER);
}

static void t_a_primed_sequence_takes_a_held_prefix(ctest_t *test) {
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NOTES);
    resv_kit_text(1, RESERVATIONS_FIELD_NOTES, NOTES);
    log_part(1, RESERVATIONS_FIELD_NOTES, 2, OTHER);
    CHECK(test, resv_kit_converted());
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_SET), 1);
    CHECK_EQ_U64(test, resv_kit_length(kit_find(RESERVATIONS_SET, 0), RESERVATIONS_FIELD_NOTES), sizeof OTHER - 1u);
    text_is(test, stored(1, RESERVATIONS_FIELD_NOTES), OTHER);
}

static void t_a_sequence_across_runs_completes_as_a_text_set(ctest_t *test) {
    old_people_text_t added;
    uint32_t corr;
    memset(&added, 0, sizeof added);
    added.person = 1;
    memcpy(added.text, "Ana", 3);
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NOTES);
    log_part(1, RESERVATIONS_FIELD_NOTES, 0, NOTES);
    corr = kit_log_called(PERSON, NOW);
    kit_log(OLD_PEOPLE_ADDED, corr, &added, sizeof added);
    log_part(1, RESERVATIONS_FIELD_NOTES, 1, NOTES);
    log_part(1, RESERVATIONS_FIELD_NOTES, 2, NOTES);
    CHECK(test, resv_kit_converted());
    CHECK_EQ_U64(test, resv_kit_length(kit_find(RESERVATIONS_SET, 0), RESERVATIONS_FIELD_NOTES), 0);
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_TEXT_SET), 1);
    CHECK(test, kit_find(RESERVATIONS_TEXT_SET, 0) > kit_find(PEOPLE_ADDED, 0));
    text_is(test, stored(1, RESERVATIONS_FIELD_NOTES), NOTES);
}

static void t_an_undeclared_text_follows_its_set(ctest_t *test) {
    int set;
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME);
    resv_kit_text(1, RESERVATIONS_FIELD_PHONE, "+100200");
    CHECK(test, resv_kit_converted());
    set = kit_find(RESERVATIONS_SET, 0);
    CHECK(test, set >= 0 && kit_find(RESERVATIONS_TEXT_SET, 0) > set);
    CHECK_EQ_U64(test, resv_kit_length(set, RESERVATIONS_FIELD_PHONE), 0);
    CHECK_EQ_U64(test, resv_kit_book()->n_refused, 0);
}

static void t_a_part_out_of_order_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_venue_kit_reset());
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NOTES);
    log_part(1, RESERVATIONS_FIELD_NOTES, 1, NOTES);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, OLD_RESV_TEXT_SET);
}

static void t_a_request_text_without_its_request_stops(ctest_t *test) {
    convert_report report;
    uint8_t owner[16];
    resv_kit_part name = {RESERVATIONS_FIELD_NAME, 0, 0, "Mira"};
    CHECK(test, convert_venue_kit_reset());
    resv_kit_change_owner(owner, RESV_KIT_CHANGE);
    resv_kit_part_of(OLD_RESV_REQUEST_TEXT_SET, 0, owner, &name);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, OLD_RESV_REQUEST_TEXT_SET);
}

static void t_request_texts_join_in_any_field_order(ctest_t *test) {
    uint32_t corr;
    uint8_t owner[16];
    resv_kit_part notes = {RESERVATIONS_FIELD_NOTES, 0, 0, NOTES};
    resv_kit_part name = {RESERVATIONS_FIELD_NAME, 0, 0, "Mira"};
    resv_outbound outbound;
    CHECK(test, convert_venue_kit_reset());
    corr = kit_log_called(PERSON, NOW);
    resv_kit_requested(corr, 3, RESERVATIONS_TEXT_BIT_NOTES | RESERVATIONS_TEXT_BIT_NAME);
    resv_kit_change_owner(owner, RESV_KIT_CHANGE);
    for (uint8_t part = 0; part < 3; part++) {
        notes.part = part;
        resv_kit_part_of(OLD_RESV_REQUEST_TEXT_SET, corr, owner, &notes);
    }
    resv_kit_part_of(OLD_RESV_REQUEST_TEXT_SET, corr, owner, &name);
    CHECK(test, resv_kit_converted());
    CHECK_EQ_I64(test, kit_count(RESERVATIONS_REQUESTED), 1);
    CHECK(test, resv_outbound_of(resv_kit_book(), RESV_KIT_CHANGE, &outbound));
    text_is(test, outbound.text[RESERVATIONS_FIELD_NOTES - 1], NOTES);
    text_is(test, outbound.text[RESERVATIONS_FIELD_NAME - 1], "Mira");
}

CTEST_SUITE("venue_texts", {"parts_after_their_record_become_its_tail", t_parts_after_their_record_become_its_tail},
            {"a_cut_sequence_maps_to_the_record_with_text_missing",
             t_a_cut_sequence_maps_to_the_record_with_text_missing},
            {"a_cut_by_another_field_keeps_the_stored_text", t_a_cut_by_another_field_keeps_the_stored_text},
            {"a_primed_sequence_takes_the_stored_prefix", t_a_primed_sequence_takes_the_stored_prefix},
            {"a_primed_sequence_takes_a_held_prefix", t_a_primed_sequence_takes_a_held_prefix},
            {"a_sequence_across_runs_completes_as_a_text_set", t_a_sequence_across_runs_completes_as_a_text_set},
            {"an_undeclared_text_follows_its_set", t_an_undeclared_text_follows_its_set},
            {"a_part_out_of_order_stops", t_a_part_out_of_order_stops},
            {"a_request_text_without_its_request_stops", t_a_request_text_without_its_request_stops},
            {"request_texts_join_in_any_field_order", t_request_texts_join_in_any_field_order})
