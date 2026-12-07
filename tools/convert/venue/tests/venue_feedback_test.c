#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/venue/tests/venue_feedback_kit.h"

static void text_is(ctest_t *test, core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    CHECK_EQ_U64(test, text.len, length);
    if (text.len == length && length > 0) CHECK_EQ_MEM(test, text.ptr, length, expected, length);
}

static void start(ctest_t *test) {
    CHECK(test, convert_venue_kit_reset());
    fb_use();
}

static feedback_opened opened_at(ctest_t *test, int index) {
    feedback_opened event;
    memset(&event, 0, sizeof event);
    CHECK(test, index >= 0);
    if (index >= 0) memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    return event;
}

static void log_request(uint32_t corr, const char *title, const char *body) {
    fb_open_shape shape = {1, (uint16_t)strlen(title), (uint16_t)strlen(body)};
    fb_open(corr, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, corr, 1, title);
    fb_text(OLD_REQUESTS_BODY_PART, corr, 1, body);
}

static void t_opened_joins_its_title_and_body(ctest_t *test) {
    feedback_opened event;
    int index;
    start(test);
    log_request(0, "Dark mode", "Please add it");
    CHECK(test, fb_converted());
    index = kit_find(FEEDBACK_OPENED, 0);
    CHECK_EQ_I64(test, kit_count(FEEDBACK_OPENED), 1);
    event = opened_at(test, index);
    CHECK_EQ_U64(test, event.request, 1);
    CHECK_EQ_U64(test, event.author, FB_AUTHOR);
    CHECK_EQ_U64(test, event.title_bytes, 9);
    CHECK_EQ_U64(test, event.body_bytes, 13);
    CHECK_EQ_U64(test, event.kind, 1);
    CHECK_EQ_U64(test, event.missing, 0);
    if (index >= 0) CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy + sizeof event, 22, "Dark modePlease add it", 22);
    if (index >= 0) CHECK_EQ_I64(test, convert_venue_kit_records[index].head.time_us, (int64_t)FB_NOW * 1000000);
}

static void t_opened_folds_into_the_feedback_book(ctest_t *test) {
    start(test);
    log_request(0, "Dark mode", "Please add it");
    CHECK(test, fb_converted());
    CHECK_EQ_U64(test, requests_count(fb_book()), 1);
    text_is(test, requests_title(fb_book(), 1), "Dark mode");
    text_is(test, requests_body(fb_book(), 1), "Please add it");
    CHECK(test, requests_title_complete(fb_book(), 1) && requests_body_complete(fb_book(), 1));
}

static void t_a_long_title_joins_all_its_parts(ctest_t *test) {
    char title[121];
    feedback_opened event;
    int index;
    fb_long_text(title, 120, 'q');
    start(test);
    log_request(0, title, "");
    CHECK(test, fb_converted());
    index = kit_find(FEEDBACK_OPENED, 0);
    event = opened_at(test, index);
    CHECK_EQ_U64(test, event.title_bytes, 120);
    CHECK_EQ_U64(test, event.body_bytes, 0);
    CHECK_EQ_U64(test, event.missing, 0);
    if (index >= 0) CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy + sizeof event, 120, title, 120);
}

static void t_a_cut_title_maps_to_missing(ctest_t *test) {
    char title[121];
    fb_open_shape shape = {1, 120, 4};
    feedback_opened event;
    fb_long_text(title, 120, 'q');
    start(test);
    fb_open(0, &shape);
    fb_text_cut(OLD_REQUESTS_TITLE_PART, 0, 1, title);
    fb_text(OLD_REQUESTS_BODY_PART, 0, 1, "Body");
    CHECK(test, fb_converted());
    event = opened_at(test, kit_find(FEEDBACK_OPENED, 0));
    CHECK_EQ_U64(test, event.missing, FEEDBACK_MISSING_TITLE);
    CHECK_EQ_U64(test, event.title_bytes, TEXTPARTS_PART_BYTES * 2);
    CHECK_EQ_U64(test, event.body_bytes, 4);
    CHECK(test, !requests_title_complete(fb_book(), 1));
    CHECK(test, requests_body_complete(fb_book(), 1));
}

static void t_a_body_that_never_came_maps_to_missing(ctest_t *test) {
    fb_open_shape shape = {1, 5, 40};
    feedback_opened event;
    start(test);
    fb_open(0, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 1, "Title");
    CHECK(test, fb_converted());
    event = opened_at(test, kit_find(FEEDBACK_OPENED, 0));
    CHECK_EQ_U64(test, event.missing, FEEDBACK_MISSING_BODY);
    CHECK_EQ_U64(test, event.body_bytes, 0);
    CHECK(test, !requests_body_complete(fb_book(), 1));
}

static void t_an_empty_body_is_complete(ctest_t *test) {
    start(test);
    log_request(0, "Only a title", "");
    CHECK(test, fb_converted());
    CHECK_EQ_U64(test, opened_at(test, kit_find(FEEDBACK_OPENED, 0)).missing, 0);
    CHECK(test, requests_body_complete(fb_book(), 1));
}

static void t_edited_joins_the_edited_texts(ctest_t *test) {
    fb_open_shape shape = {1, 6, 6};
    feedback_edited event;
    int index;
    start(test);
    log_request(0, "Dark mode", "Please add it");
    fb_edit(0, OLD_REQUESTS_EDITS_TITLE | OLD_REQUESTS_EDITS_BODY, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 1, "Darker");
    fb_text(OLD_REQUESTS_BODY_PART, 0, 1, "Please");
    CHECK(test, fb_converted());
    index = kit_find(FEEDBACK_EDITED, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.editor, FB_AUTHOR);
    CHECK_EQ_U64(test, event.title_bytes, 6);
    CHECK_EQ_U64(test, event.body_bytes, 6);
    CHECK_EQ_U64(test, event.edits, FEEDBACK_EDITS_ALL);
    CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy + sizeof event, 12, "DarkerPlease", 12);
    text_is(test, requests_title(fb_book(), 1), "Darker");
}

static void t_an_edit_of_the_body_alone_keeps_no_title(ctest_t *test) {
    fb_open_shape shape = {1, 0, 4};
    feedback_edited event;
    int index;
    start(test);
    log_request(0, "Dark mode", "Please add it");
    fb_edit(0, OLD_REQUESTS_EDITS_BODY, &shape);
    fb_text(OLD_REQUESTS_BODY_PART, 0, 1, "Done");
    CHECK(test, fb_converted());
    index = kit_find(FEEDBACK_EDITED, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.title_bytes, 0);
    CHECK_EQ_U64(test, event.body_bytes, 4);
    CHECK_EQ_U64(test, event.missing, 0);
    text_is(test, requests_title(fb_book(), 1), "Dark mode");
    text_is(test, requests_body(fb_book(), 1), "Done");
}

CTEST_SUITE("venue_feedback", {"opened_joins_its_title_and_body", t_opened_joins_its_title_and_body},
            {"opened_folds_into_the_feedback_book", t_opened_folds_into_the_feedback_book},
            {"a_long_title_joins_all_its_parts", t_a_long_title_joins_all_its_parts},
            {"a_cut_title_maps_to_missing", t_a_cut_title_maps_to_missing},
            {"a_body_that_never_came_maps_to_missing", t_a_body_that_never_came_maps_to_missing},
            {"an_empty_body_is_complete", t_an_empty_body_is_complete},
            {"edited_joins_the_edited_texts", t_edited_joins_the_edited_texts},
            {"an_edit_of_the_body_alone_keeps_no_title", t_an_edit_of_the_body_alone_keeps_no_title})
