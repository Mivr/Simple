#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

static char text[FEEDBACK_COMMENT_MAX + 2];

static bool start(void) {
    return requests_bench_open() && bench_seed_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Lamps", "Dim.") == 1;
}

static bool image_with_requests(uint32_t count) {
    requests_book *image = bench_image();
    memcpy(image, requests_bench_book(), sizeof *image);
    for (uint32_t place = requests_bench_book()->n_requests; place < count; place++) {
        requests_entry *entry = &image->request[place];
        entry->created_utc = BENCH_NOW;
        entry->changed_utc = BENCH_NOW;
        entry->author = BENCH_TEO;
        entry->changed_by = BENCH_TEO;
        entry->kind = FEEDBACK_KIND_FEATURE;
        entry->status = FEEDBACK_STATUS_NEW;
        entry->title_len = 1;
        entry->title[0] = 'x';
        entry->body_at = image->body_used;
    }
    image->n_requests = count;
    return bench_preset_image();
}

static bool image_with(uint32_t comments, uint32_t changes) {
    requests_book *image = bench_image();
    memcpy(image, requests_bench_book(), sizeof *image);
    image->n_comments = comments;
    image->n_changes = changes;
    image->request[0].n_comments = (uint16_t)comments;
    return bench_preset_image();
}

static uint8_t reason_of_last(void) {
    if (requests_bench_kind(0) == FEEDBACK_REJECTED) return bench_payload(0)[offsetof(feedback_rejected, reason)];
    return 0;
}

static uint8_t toggle_status(uint32_t number) {
    bench_status change = {BENCH_TEO, 1, 0, number % 2u == 0 ? FEEDBACK_STATUS_ACCEPTED : FEEDBACK_STATUS_PLANNED, NULL};
    return bench_status_request(&change) == EVTEST_OK ? reason_of_last() : 0xFF;
}

static uint8_t edit_one(void) {
    bench_edit change = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, ""};
    return bench_edit_request(&change) == EVTEST_OK ? reason_of_last() : 0xFF;
}

static void t_the_last_request_is_accepted_then_full(ctest_t *test) {
    CHECK(test, requests_bench_open());
    CHECK(test, image_with_requests(FEEDBACK_CAP - 1u));
    CHECK_EQ_I64(test, bench_open_request(BENCH_MIRA, FEEDBACK_KIND_BUG, "Last", "slot"), EVTEST_OK);
    CHECK(test, bench_changed_as(FEEDBACK_TOOL_REQUEST_FEATURE, FEEDBACK_CAP));
    CHECK(test, requests_bench_text_is(requests_title(requests_bench_book(), FEEDBACK_CAP), "Last"));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), FEEDBACK_CAP), "slot"));
    CHECK_EQ_I64(test, bench_open_request(BENCH_MIRA, FEEDBACK_KIND_BUG, "More", ""), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_FULL);
    CHECK_EQ_U64(test, requests_bench_book()->n_requests, FEEDBACK_CAP);
    CHECK_EQ_U64(test, requests_bench_book()->n_rejected, 1);
}

static void t_a_full_list_still_takes_comments_and_status_changes(ctest_t *test) {
    bench_status done = {BENCH_TEO, FEEDBACK_CAP, 0, FEEDBACK_STATUS_DONE, NULL};
    CHECK(test, requests_bench_open());
    CHECK(test, image_with_requests(FEEDBACK_CAP));
    CHECK_EQ_I64(test, bench_comment_request(BENCH_MIRA, FEEDBACK_CAP, "Still here"), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_COMMENTED));
    CHECK_EQ_I64(test, bench_status_request(&done), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_STATUS_SET));
}

static void t_the_last_comment_is_accepted_then_full(ctest_t *test) {
    bench_status done = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_DONE, NULL};
    CHECK(test, start());
    CHECK(test, image_with(FEEDBACK_COMMENTS_CAP - 1u, 0));
    CHECK_EQ_I64(test, bench_comment_request(BENCH_MIRA, 1, "Last word"), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_COMMENTED));
    CHECK(test, requests_bench_text_is(requests_comment_text(requests_bench_book(), &requests_bench_book()->comment[FEEDBACK_COMMENTS_CAP - 1u]), "Last word"));
    CHECK_EQ_I64(test, bench_comment_request(BENCH_MIRA, 1, "More"), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_COMMENTS_FULL);
    CHECK_EQ_U64(test, requests_bench_book()->n_comments, FEEDBACK_COMMENTS_CAP);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].n_comments, FEEDBACK_COMMENTS_CAP);
    CHECK_EQ_I64(test, bench_status_request(&done), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_STATUS_SET));
}

static void check_history_is_full(ctest_t *test) {
    bench_status withdraw = {BENCH_MIRA, 1, 0, FEEDBACK_STATUS_WITHDRAWN, NULL};
    CHECK_EQ_U64(test, requests_bench_book()->n_changes, FEEDBACK_CHANGES_CAP);
    CHECK_EQ_U64(test, toggle_status(1), FEEDBACK_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(test, edit_one(), FEEDBACK_REJECT_CHANGES_FULL);
    CHECK_EQ_I64(test, bench_status_request(&withdraw), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(test, requests_bench_book()->n_changes, FEEDBACK_CHANGES_CAP);
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, "Comments still work"), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_COMMENTED));
}

static void t_the_last_change_as_a_status_change_then_full(ctest_t *test) {
    bench_status last = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_IN_PROGRESS, NULL};
    CHECK(test, start());
    CHECK(test, image_with(0, FEEDBACK_CHANGES_CAP - 1u));
    CHECK_EQ_I64(test, bench_status_request(&last), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_STATUS_SET));
    CHECK_EQ_U64(test, requests_bench_book()->change[FEEDBACK_CHANGES_CAP - 1u].status, FEEDBACK_STATUS_IN_PROGRESS);
    check_history_is_full(test);
}

static void t_the_last_change_as_an_edit_then_full(ctest_t *test) {
    bench_edit last = {BENCH_MIRA, 1, FEEDBACK_EDITS_TITLE, "Final", NULL};
    CHECK(test, start());
    CHECK(test, image_with(0, FEEDBACK_CHANGES_CAP - 1u));
    CHECK_EQ_I64(test, bench_edit_request(&last), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_EDITED));
    CHECK_EQ_U64(test, requests_bench_book()->change[FEEDBACK_CHANGES_CAP - 1u].edits, FEEDBACK_EDITS_TITLE);
    CHECK(test, requests_bench_text_is(requests_title(requests_bench_book(), 1), "Final"));
    check_history_is_full(test);
}

static bool pool_nearly_full(uint32_t room) {
    requests_book *image = bench_image();
    memcpy(image, requests_bench_book(), sizeof *image);
    image->body_used = REQUESTS_BODY_POOL_BYTES - room;
    image->comment_used = REQUESTS_COMMENT_POOL_BYTES - room;
    return bench_preset_image();
}

static void t_a_body_that_does_not_fit_the_pool_is_full(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, pool_nearly_full(3));
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", "four"), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_FULL);
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", "123"), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_OPENED));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 2), "123"));
    CHECK_EQ_U64(test, requests_bench_book()->body_used, REQUESTS_BODY_POOL_BYTES);
}

static void t_a_comment_that_does_not_fit_the_pool_is_comments_full(ctest_t *test) {
    memset(text, 'c', 4);
    CHECK(test, start());
    CHECK(test, pool_nearly_full(3));
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, text), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_COMMENTS_FULL);
    text[3] = '\0';
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, text), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_COMMENTED));
    CHECK_EQ_U64(test, requests_bench_book()->comment_used, REQUESTS_COMMENT_POOL_BYTES);
}

static void t_an_edit_that_does_not_fit_the_pool_is_changes_full(ctest_t *test) {
    bench_edit longer = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "12345678"};
    bench_edit exact = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "1234567"};
    CHECK(test, start());
    CHECK(test, pool_nearly_full(3));
    CHECK_EQ_I64(test, bench_edit_request(&longer), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_CHANGES_FULL);
    CHECK_EQ_I64(test, bench_edit_request(&exact), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_EDITED));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 1), "1234567"));
    CHECK_EQ_U64(test, requests_bench_book()->body_used, REQUESTS_BODY_POOL_BYTES);
}

CTEST_SUITE("requests_capacity",
            {"the_last_request_is_accepted_then_full", t_the_last_request_is_accepted_then_full},
            {"a_full_list_still_takes_comments_and_status_changes", t_a_full_list_still_takes_comments_and_status_changes},
            {"the_last_comment_is_accepted_then_full", t_the_last_comment_is_accepted_then_full},
            {"the_last_change_as_a_status_change_then_full", t_the_last_change_as_a_status_change_then_full},
            {"the_last_change_as_an_edit_then_full", t_the_last_change_as_an_edit_then_full},
            {"a_body_that_does_not_fit_the_pool_is_full", t_a_body_that_does_not_fit_the_pool_is_full},
            {"a_comment_that_does_not_fit_the_pool_is_comments_full", t_a_comment_that_does_not_fit_the_pool_is_comments_full},
            {"an_edit_that_does_not_fit_the_pool_is_changes_full", t_an_edit_that_does_not_fit_the_pool_is_changes_full})
