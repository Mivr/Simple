#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/front/tests/front_build.h"
#include "tools/convert/front/tests/front_kit.h"

enum { CORR_ONE = 7, CORR_TWO = 8 };

typedef struct raw_part {
    uint32_t owner;
    uint8_t field;
    uint8_t part;
    uint8_t n_parts;
    uint8_t len;
} raw_part;

static convert_report report;

static void log_part(uint32_t corr, const raw_part *spec) {
    old_notify_part_t part;
    memset(&part, 0, sizeof part);
    memcpy(part.owner, &spec->owner, sizeof spec->owner);
    part.field = spec->field;
    part.part = spec->part;
    part.n_parts = spec->n_parts;
    part.len = spec->len;
    memset(part.text, 'x', spec->len);
    convert_front_kit_log(OLD_NOTIFY_NOTE_SET, corr, &part, sizeof part);
}

static void stops_with(ctest_t *test, const char *field, uint64_t value) {
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_MAPPING);
    CHECK(test, report.field != NULL && strcmp(report.field, field) == 0);
    CHECK_EQ_U64(test, report.value, value);
    CHECK_EQ_U64(test, report.kind, NOTIFY_DONE);
}

static void t_a_done_with_a_note_and_no_part_is_a_cut_note(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 20, BUILD_NOW);
    stops_with(test, "note_incomplete", 20);
}

static void t_a_note_with_only_its_first_part_is_a_cut_note(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 70, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 2, 52});
    stops_with(test, "note_incomplete", 70);
}

static void t_another_record_cuts_a_note_in_progress(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 70, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 2, 52});
    build_log_opened(CORR_ONE, &spec);
    stops_with(test, "note_incomplete", 70);
}

static void t_a_note_continued_in_another_group_is_a_cut_note(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 70, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 2, 52});
    log_part(CORR_TWO, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 1, 2, 18});
    stops_with(test, "note_incomplete", 70);
}

static void t_a_record_between_two_parts_stops(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 70, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 2, 52});
    build_log_opened(CORR_ONE, &spec);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 1, 2, 18});
    stops_with(test, "note_incomplete", 70);
}

static void t_a_part_that_skips_one_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 70, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 3, 52});
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 2, 3, 18});
    stops_with(test, "note_part", 3);
}

static void t_a_part_with_no_done_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 1, 5});
    stops_with(test, "note_without_done", 1);
}

static void t_a_part_after_a_complete_note_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 5, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 1, 5});
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 1, 5});
    stops_with(test, "note_without_done", 3);
}

static void t_a_part_of_another_notification_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 5, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){4, OLD_NOTIFY_NOTE_FIELD, 0, 1, 5});
    stops_with(test, "note_part", 2);
}

static void t_a_part_of_another_field_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 5, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, 2, 0, 1, 5});
    stops_with(test, "note_part", 2);
}

static void t_a_part_out_of_order_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 70, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 1, 2, 18});
    stops_with(test, "note_part", 2);
}

static void t_a_part_longer_than_the_note_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 10, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 1, 11});
    stops_with(test, "note_part", 2);
}

static void t_a_first_part_longer_than_the_note_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 30, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 2, 52});
    stops_with(test, "note_part", 2);
}

static void t_a_part_out_of_order_stops_with_note_part(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 70, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 3, 52});
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 1, 2, 18});
    stops_with(test, "note_part", 3);
}

static void t_a_last_part_that_leaves_the_note_short_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 70, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 2, 52});
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 1, 2, 10});
    stops_with(test, "note_part", 3);
}

static void t_an_owner_id_with_a_byte_past_four_stops(ctest_t *test) {
    old_notify_part_t part;
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_ONE, 3, 5, BUILD_NOW);
    memset(&part, 0, sizeof part);
    part.owner[0] = 3;
    part.owner[9] = 1;
    part.field = OLD_NOTIFY_NOTE_FIELD;
    part.n_parts = 1;
    part.len = 5;
    convert_front_kit_log(OLD_NOTIFY_NOTE_SET, CORR_ONE, &part, sizeof part);
    stops_with(test, "note_part", 2);
}

static void t_a_note_longer_than_160_bytes_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(0, 3, 161, BUILD_NOW);
    stops_with(test, "note_bytes", 161);
}

static void t_a_done_with_a_reserved_byte_stops(ctest_t *test) {
    old_notify_done_t old;
    memset(&old, 0, sizeof old);
    old.notification = 1;
    old.person = BUILD_PERSON;
    old.reserved[4] = 1;
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_log(OLD_NOTIFY_DONE, 0, &old, sizeof old);
    stops_with(test, "reserved", 0);
}

static void t_a_person_zero_stops_with_its_field(ctest_t *test) {
    old_notify_done_t old;
    memset(&old, 0, sizeof old);
    old.notification = 1;
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_log(OLD_NOTIFY_DONE, 0, &old, sizeof old);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_RANGE);
    CHECK(test, report.field != NULL && strcmp(report.field, "person") == 0);
}

static void t_a_notification_past_the_list_stops_with_its_field(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(0, NOTIFY_CAP + 1u, 0, BUILD_NOW);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_RANGE);
    CHECK(test, report.field != NULL && strcmp(report.field, "notification") == 0);
    CHECK_EQ_U64(test, report.value, NOTIFY_CAP + 1u);
}

static void t_a_note_that_fills_the_pool_exactly_converts(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_front.pool_used = ALERTS_NOTE_POOL - 5;
    build_log_done(CORR_ONE, 3, 5, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 1, 5});
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, convert_front_kit_front.pool_used, ALERTS_NOTE_POOL);
}

static void t_a_note_past_the_pool_stops_with_the_bytes_needed(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_front.pool_used = ALERTS_NOTE_POOL - 4;
    build_log_done(CORR_ONE, 3, 5, BUILD_NOW);
    log_part(CORR_ONE, &(raw_part){3, OLD_NOTIFY_NOTE_FIELD, 0, 1, 5});
    stops_with(test, "note_pool_bytes", ALERTS_NOTE_POOL + 1u);
    CHECK(test, report.in_tail);
}

static void t_an_unknown_command_in_a_rejection_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_rejected(0, 1, OLD_NOTIFY_RAISE, 1);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_MAPPING);
    CHECK(test, report.field != NULL && strcmp(report.field, "command") == 0);
    CHECK_EQ_U64(test, report.value, OLD_NOTIFY_RAISE);
    CHECK_EQ_U64(test, report.kind, NOTIFY_REFUSED);
}

static void t_a_rejection_with_a_reserved_byte_stops(ctest_t *test) {
    old_notify_rejected_t old;
    memset(&old, 0, sizeof old);
    old.command = OLD_NOTIFY_MARK_DONE;
    old.reason = 1;
    old.reserved = 9;
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_log(OLD_NOTIFY_REJECTED, 0, &old, sizeof old);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.value, 9);
}

static void t_a_reason_out_of_range_stops_with_its_field(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_rejected(0, 1, OLD_NOTIFY_MARK_DONE, 9);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_RANGE);
    CHECK(test, report.field != NULL && strcmp(report.field, "reason") == 0);
}

CTEST_SUITE("front_note", {"a_done_with_a_note_and_no_part_is_a_cut_note", t_a_done_with_a_note_and_no_part_is_a_cut_note},
            {"a_note_with_only_its_first_part_is_a_cut_note", t_a_note_with_only_its_first_part_is_a_cut_note},
            {"another_record_cuts_a_note_in_progress", t_another_record_cuts_a_note_in_progress},
            {"a_note_continued_in_another_group_is_a_cut_note", t_a_note_continued_in_another_group_is_a_cut_note},
            {"a_record_between_two_parts_stops", t_a_record_between_two_parts_stops},
            {"a_part_that_skips_one_stops", t_a_part_that_skips_one_stops},
            {"a_first_part_longer_than_the_note_stops", t_a_first_part_longer_than_the_note_stops},
            {"a_part_out_of_order_stops_with_note_part", t_a_part_out_of_order_stops_with_note_part},
            {"a_part_with_no_done_stops", t_a_part_with_no_done_stops},
            {"a_part_after_a_complete_note_stops", t_a_part_after_a_complete_note_stops},
            {"a_part_of_another_notification_stops", t_a_part_of_another_notification_stops},
            {"a_part_of_another_field_stops", t_a_part_of_another_field_stops},
            {"a_part_out_of_order_stops", t_a_part_out_of_order_stops},
            {"a_part_longer_than_the_note_stops", t_a_part_longer_than_the_note_stops},
            {"a_last_part_that_leaves_the_note_short_stops", t_a_last_part_that_leaves_the_note_short_stops},
            {"an_owner_id_with_a_byte_past_four_stops", t_an_owner_id_with_a_byte_past_four_stops},
            {"a_note_longer_than_160_bytes_stops", t_a_note_longer_than_160_bytes_stops},
            {"a_done_with_a_reserved_byte_stops", t_a_done_with_a_reserved_byte_stops},
            {"a_person_zero_stops_with_its_field", t_a_person_zero_stops_with_its_field},
            {"a_notification_past_the_list_stops_with_its_field", t_a_notification_past_the_list_stops_with_its_field},
            {"a_note_that_fills_the_pool_exactly_converts", t_a_note_that_fills_the_pool_exactly_converts},
            {"a_note_past_the_pool_stops_with_the_bytes_needed", t_a_note_past_the_pool_stops_with_the_bytes_needed},
            {"an_unknown_command_in_a_rejection_stops", t_an_unknown_command_in_a_rejection_stops},
            {"a_rejection_with_a_reserved_byte_stops", t_a_rejection_with_a_reserved_byte_stops},
            {"a_reason_out_of_range_stops_with_its_field", t_a_reason_out_of_range_stops_with_its_field})
