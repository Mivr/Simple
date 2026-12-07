#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/venue/tests/venue_feedback_kit.h"

static void start(ctest_t *test) {
    CHECK(test, convert_venue_kit_reset());
    fb_use();
}

static void stops(ctest_t *test, uint16_t old_type) {
    convert_report report;
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, old_type);
}

static void t_a_part_without_its_record_stops(ctest_t *test) {
    start(test);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 1, "Title");
    stops(test, OLD_REQUESTS_TITLE_PART);
}

static void t_a_part_of_another_request_stops(ctest_t *test) {
    fb_open_shape shape = {1, 5, 0};
    start(test);
    fb_open(0, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 2, "Title");
    stops(test, OLD_REQUESTS_TITLE_PART);
}

static void t_a_part_of_an_undeclared_field_stops(ctest_t *test) {
    fb_open_shape shape = {1, 0, 4};
    start(test);
    fb_open(0, &shape);
    fb_edit(0, OLD_REQUESTS_EDITS_BODY, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 1, "Oops");
    stops(test, OLD_REQUESTS_TITLE_PART);
}

static void t_a_part_the_old_fold_refused_stops(ctest_t *test) {
    fb_open_shape shape = {1, 3, 0};
    start(test);
    fb_open(0, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 1, "Title");
    stops(test, OLD_REQUESTS_TITLE_PART);
}

static void t_a_part_in_another_group_stops(ctest_t *test) {
    fb_open_shape shape = {1, 5, 0};
    uint32_t first;
    uint32_t second;
    start(test);
    first = kit_log_called(FB_PERSON, FB_NOW);
    fb_open(first, &shape);
    second = kit_log_called(FB_PERSON, FB_NOW + 1);
    fb_text(OLD_REQUESTS_TITLE_PART, second, 1, "Title");
    stops(test, OLD_REQUESTS_TITLE_PART);
}

static void t_a_note_byte_past_its_length_stops(ctest_t *test) {
    old_requests_status_t old;
    memset(&old, 0, sizeof old);
    old.at_utc = FB_NOW;
    old.request = 1;
    old.person = FB_AUTHOR;
    old.status = 2;
    old.from = 1;
    old.note_len = 3;
    memcpy(old.note, "abc", 3);
    old.note[10] = 'x';
    start(test);
    kit_log(OLD_REQUESTS_STATUS_SET, 0, &old, sizeof old);
    stops(test, OLD_REQUESTS_STATUS_SET);
}

static void t_an_unknown_command_in_a_rejection_stops(ctest_t *test) {
    start(test);
    fb_rejected(0, OLD_REQUESTS_COMMENT + 1, 4);
    stops(test, OLD_REQUESTS_REJECTED);
    start(test);
    fb_rejected(0, OLD_REQUESTS_OPEN - 1, 4);
    stops(test, OLD_REQUESTS_REJECTED);
}

static void t_a_title_length_without_its_edit_bit_stops(ctest_t *test) {
    fb_open_shape shape = {1, 3, 4};
    start(test);
    fb_edit(0, OLD_REQUESTS_EDITS_BODY, &shape);
    stops(test, OLD_REQUESTS_EDITED);
}

static void t_a_reserved_byte_without_a_place_stops(ctest_t *test) {
    old_requests_comment_t old;
    memset(&old, 0, sizeof old);
    old.comment_id = 1;
    old.request = 1;
    old.len = 1;
    old.reserved = 1;
    start(test);
    kit_log(OLD_REQUESTS_COMMENTED, 0, &old, sizeof old);
    stops(test, OLD_REQUESTS_COMMENTED);
}

CTEST_SUITE("venue_feedback_stops", {"a_part_without_its_record_stops", t_a_part_without_its_record_stops},
            {"a_part_of_another_request_stops", t_a_part_of_another_request_stops},
            {"a_part_of_an_undeclared_field_stops", t_a_part_of_an_undeclared_field_stops},
            {"a_part_the_old_fold_refused_stops", t_a_part_the_old_fold_refused_stops},
            {"a_part_in_another_group_stops", t_a_part_in_another_group_stops},
            {"a_note_byte_past_its_length_stops", t_a_note_byte_past_its_length_stops},
            {"an_unknown_command_in_a_rejection_stops", t_an_unknown_command_in_a_rejection_stops},
            {"a_title_length_without_its_edit_bit_stops", t_a_title_length_without_its_edit_bit_stops},
            {"a_reserved_byte_without_a_place_stops", t_a_reserved_byte_without_a_place_stops})
