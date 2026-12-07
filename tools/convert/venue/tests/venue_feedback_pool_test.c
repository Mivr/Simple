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

static void stopped_by(ctest_t *test, uint16_t kind, const char *pool, uint64_t value) {
    convert_report report;
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.system, CLUB_VENUE);
    CHECK_EQ_U64(test, report.kind, kind);
    CHECK(test, report.field != NULL);
    if (report.field != NULL) CHECK_EQ_STR(test, report.field, pool);
    CHECK_EQ_U64(test, report.value, value);
    CHECK(test, report.in_tail);
}

static void log_request(const char *title, const char *body) {
    fb_open_shape shape = {1, (uint16_t)strlen(title), (uint16_t)strlen(body)};
    fb_open(0, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 1, title);
    fb_text(OLD_REQUESTS_BODY_PART, 0, 1, body);
}

static void t_a_body_that_exactly_fills_the_pool_converts(ctest_t *test) {
    start(test);
    kit_venue.feedback.book.body_used = REQUESTS_BODY_POOL_BYTES - 3;
    log_request("T", "abc");
    CHECK(test, fb_converted());
    CHECK_EQ_U64(test, fb_book()->body_used, REQUESTS_BODY_POOL_BYTES);
}

static void t_a_full_body_pool_stops_with_kind_and_size(ctest_t *test) {
    start(test);
    kit_venue.feedback.book.body_used = REQUESTS_BODY_POOL_BYTES - 2;
    log_request("T", "abc");
    stopped_by(test, FEEDBACK_OPENED, "body_pool_bytes", REQUESTS_BODY_POOL_BYTES + 1);
}

static void t_an_edit_that_overflows_the_body_pool_stops(ctest_t *test) {
    fb_open_shape shape = {1, 0, 4};
    start(test);
    kit_venue.feedback.book.body_used = REQUESTS_BODY_POOL_BYTES - 3;
    log_request("T", "abc");
    fb_edit(0, OLD_REQUESTS_EDITS_BODY, &shape);
    fb_text(OLD_REQUESTS_BODY_PART, 0, 1, "abcd");
    stopped_by(test, FEEDBACK_EDITED, "body_pool_bytes", REQUESTS_BODY_POOL_BYTES + 1);
}

static void t_an_edit_that_shrinks_a_full_pool_converts(ctest_t *test) {
    fb_open_shape shape = {1, 0, 2};
    start(test);
    kit_venue.feedback.book.body_used = REQUESTS_BODY_POOL_BYTES - 3;
    log_request("T", "abc");
    fb_edit(0, OLD_REQUESTS_EDITS_BODY, &shape);
    fb_text(OLD_REQUESTS_BODY_PART, 0, 1, "ab");
    CHECK(test, fb_converted());
    CHECK_EQ_U64(test, fb_book()->body_used, REQUESTS_BODY_POOL_BYTES - 1);
}

static void t_a_full_comment_pool_stops_with_kind_and_size(ctest_t *test) {
    start(test);
    kit_venue.feedback.book.comment_used = REQUESTS_COMMENT_POOL_BYTES - 1;
    log_request("T", "");
    fb_comment(0, 1, 1, 2);
    fb_text(OLD_REQUESTS_COMMENT_PART, 0, 1, "ab");
    stopped_by(test, FEEDBACK_COMMENTED, "comment_pool_bytes", REQUESTS_COMMENT_POOL_BYTES + 1);
}

static void t_a_comment_that_exactly_fills_the_pool_converts(ctest_t *test) {
    start(test);
    kit_venue.feedback.book.comment_used = REQUESTS_COMMENT_POOL_BYTES - 2;
    log_request("T", "");
    fb_comment(0, 1, 1, 2);
    fb_text(OLD_REQUESTS_COMMENT_PART, 0, 1, "ab");
    CHECK(test, fb_converted());
    CHECK_EQ_U64(test, fb_book()->comment_used, REQUESTS_COMMENT_POOL_BYTES);
}

static void t_a_request_that_does_not_apply_never_stops_on_a_pool(ctest_t *test) {
    fb_open_shape shape = {9, 1, 3};
    start(test);
    kit_venue.feedback.book.body_used = REQUESTS_BODY_POOL_BYTES;
    fb_open(0, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 9, "T");
    fb_text(OLD_REQUESTS_BODY_PART, 0, 9, "abc");
    CHECK(test, fb_converted());
    CHECK_EQ_U64(test, fb_book()->n_requests, 0);
    CHECK_EQ_U64(test, fb_book()->n_unapplied, 1);
}

CTEST_SUITE("venue_feedback_pool",
            {"a_body_that_exactly_fills_the_pool_converts", t_a_body_that_exactly_fills_the_pool_converts},
            {"a_full_body_pool_stops_with_kind_and_size", t_a_full_body_pool_stops_with_kind_and_size},
            {"an_edit_that_overflows_the_body_pool_stops", t_an_edit_that_overflows_the_body_pool_stops},
            {"an_edit_that_shrinks_a_full_pool_converts", t_an_edit_that_shrinks_a_full_pool_converts},
            {"a_full_comment_pool_stops_with_kind_and_size", t_a_full_comment_pool_stops_with_kind_and_size},
            {"a_comment_that_exactly_fills_the_pool_converts", t_a_comment_that_exactly_fills_the_pool_converts},
            {"a_request_that_does_not_apply_never_stops_on_a_pool",
             t_a_request_that_does_not_apply_never_stops_on_a_pool})
