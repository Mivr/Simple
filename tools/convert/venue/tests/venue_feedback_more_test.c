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

static void log_request(uint32_t corr, const char *title) {
    fb_open_shape shape = {1, (uint16_t)strlen(title), 0};
    fb_open(corr, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, corr, 1, title);
}

static void t_status_set_carries_its_note_and_time(ctest_t *test) {
    feedback_status_set event;
    int index;
    start(test);
    log_request(0, "Dark mode");
    fb_status(0, 1, FEEDBACK_STATUS_ACCEPTED, "Soon");
    CHECK(test, fb_converted());
    index = kit_find(FEEDBACK_STATUS_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.request, 1);
    CHECK_EQ_U64(test, event.changer, FB_AUTHOR);
    CHECK_EQ_U64(test, event.status, FEEDBACK_STATUS_ACCEPTED);
    CHECK_EQ_U64(test, event.from_status, FEEDBACK_STATUS_NEW);
    CHECK_EQ_U64(test, event.note_bytes, 4);
    CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy + sizeof event, 4, "Soon", 4);
    CHECK_EQ_I64(test, convert_venue_kit_records[index].head.time_us, (int64_t)(FB_NOW + 30) * 1000000);
    CHECK_EQ_U64(test, fb_book()->request[0].status, FEEDBACK_STATUS_ACCEPTED);
}

static void t_commented_joins_its_text(ctest_t *test) {
    feedback_commented event;
    int index;
    start(test);
    log_request(0, "Dark mode");
    fb_comment(0, 1, 1, 11);
    fb_text(OLD_REQUESTS_COMMENT_PART, 0, 1, "Nice idea!!");
    CHECK(test, fb_converted());
    index = kit_find(FEEDBACK_COMMENTED, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.comment, 1);
    CHECK_EQ_U64(test, event.request, 1);
    CHECK_EQ_U64(test, event.author, FB_AUTHOR + 1);
    CHECK_EQ_U64(test, event.text_bytes, 11);
    CHECK_EQ_U64(test, event.missing, 0);
    CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy + sizeof event, 11, "Nice idea!!", 11);
    CHECK_EQ_I64(test, convert_venue_kit_records[index].head.time_us, (int64_t)(FB_NOW + 20) * 1000000);
    CHECK_EQ_U64(test, fb_book()->n_comments, 1);
}

static void t_a_cut_comment_maps_to_missing(ctest_t *test) {
    char text[101];
    feedback_commented event;
    int index;
    fb_long_text(text, 100, 'c');
    start(test);
    log_request(0, "Dark mode");
    fb_comment(0, 1, 1, 100);
    fb_text_cut(OLD_REQUESTS_COMMENT_PART, 0, 1, text);
    CHECK(test, fb_converted());
    index = kit_find(FEEDBACK_COMMENTED, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.missing, 1);
    CHECK_EQ_U64(test, event.text_bytes, TEXTPARTS_PART_BYTES);
    CHECK(test, !requests_comment_complete(&fb_book()->comment[0]));
}

static void t_rejected_maps_its_command(ctest_t *test) {
    feedback_rejected event;
    start(test);
    for (uint16_t command = OLD_REQUESTS_OPEN; command <= OLD_REQUESTS_COMMENT; command++) fb_rejected(0, command, 6);
    CHECK(test, fb_converted());
    CHECK_EQ_I64(test, kit_count(FEEDBACK_REJECTED), 5);
    for (int number = 0; number < 5; number++) {
        int index = kit_find(FEEDBACK_REJECTED, number == 0 ? 0 : 1 + kit_find(FEEDBACK_REJECTED, 0) + number - 1);
        CHECK(test, index >= 0);
        if (index < 0) return;
        memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
        CHECK_EQ_U64(test, event.command, 1 + (uint32_t)number);
        CHECK_EQ_U64(test, event.subject, FB_AUTHOR);
        CHECK_EQ_U64(test, event.reason, 6);
        CHECK_EQ_U64(test, event.field, 2);
    }
    CHECK_EQ_U64(test, fb_book()->n_rejected, 5);
}

static void t_a_rejection_waits_behind_its_request(ctest_t *test) {
    fb_open_shape shape = {1, 5, 4};
    feedback_opened event;
    int opened;
    int rejected;
    start(test);
    fb_open(0, &shape);
    fb_text(OLD_REQUESTS_TITLE_PART, 0, 1, "Title");
    fb_rejected(0, OLD_REQUESTS_OPEN + 1, 11);
    fb_text(OLD_REQUESTS_BODY_PART, 0, 1, "Body");
    CHECK(test, fb_converted());
    opened = kit_find(FEEDBACK_OPENED, 0);
    rejected = kit_find(FEEDBACK_REJECTED, 0);
    CHECK(test, opened >= 0 && rejected > opened);
    if (opened < 0) return;
    memcpy(&event, convert_venue_kit_records[opened].copy, sizeof event);
    CHECK_EQ_U64(test, event.title_bytes, 5);
    CHECK_EQ_U64(test, event.body_bytes, 4);
    CHECK_EQ_U64(test, event.missing, 0);
}

static void t_the_queue_of_rejections_is_bounded(ctest_t *test) {
    start(test);
    log_request(0, "Title");
    for (int count = 0; count < 10; count++) fb_rejected(0, OLD_REQUESTS_OPEN + 1, 11);
    CHECK(test, fb_converted());
    CHECK_EQ_I64(test, kit_count(FEEDBACK_REJECTED), 10);
    CHECK(test, kit_find(FEEDBACK_REJECTED, 0) > kit_find(FEEDBACK_OPENED, 0));
}

CTEST_SUITE("venue_feedback_more", {"status_set_carries_its_note_and_time", t_status_set_carries_its_note_and_time},
            {"commented_joins_its_text", t_commented_joins_its_text},
            {"a_cut_comment_maps_to_missing", t_a_cut_comment_maps_to_missing},
            {"rejected_maps_its_command", t_rejected_maps_its_command},
            {"a_rejection_waits_behind_its_request", t_a_rejection_waits_behind_its_request},
            {"the_queue_of_rejections_is_bounded", t_the_queue_of_rejections_is_bounded})
