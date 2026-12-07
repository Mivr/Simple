#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

static requests_book before;

static bool start(void) {
    return requests_bench_open() && bench_seed_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Lamps", "Dim.") == 1;
}

static bool preset_counts(uint32_t requests, uint32_t comments, uint32_t changes) {
    requests_book *image = bench_image();
    memcpy(image, requests_bench_book(), sizeof *image);
    image->n_requests = requests;
    image->n_comments = comments;
    image->n_changes = changes;
    return bench_preset_image();
}

static uint8_t reason_of_last(void) {
    if (requests_bench_kind(0) == FEEDBACK_REJECTED) return bench_payload(0)[offsetof(feedback_rejected, reason)];
    return 0;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    feedback_opened opened = {.request = FEEDBACK_CAP + 1u, .author = BENCH_TEO, .title_bytes = 2, .kind = 1};
    feedback_edited edited = {.request = FEEDBACK_CAP + 1u, .editor = BENCH_TEO, .title_bytes = 2, .edits = 1};
    feedback_status_set status = {.request = UINT32_MAX, .changer = BENCH_TEO, .status = 2, .from_status = 1};
    feedback_commented commented = {.comment = 1, .request = FEEDBACK_CAP + 1u, .author = BENCH_TEO, .text_bytes = 2};
    bench_message messages[] = {
        {FEEDBACK_OPENED, &opened, sizeof opened, {"ab", 2}, {NULL, 0}},
        {FEEDBACK_EDITED, &edited, sizeof edited, {"ab", 2}, {NULL, 0}},
        {FEEDBACK_STATUS_SET, &status, sizeof status, {NULL, 0}, {NULL, 0}},
        {FEEDBACK_COMMENTED, &commented, sizeof commented, {"ab", 2}, {NULL, 0}},
    };
    CHECK(test, start());
    CHECK(test, preset_counts(FEEDBACK_CAP, 0, 0));
    memcpy(&before, requests_bench_book(), sizeof before);
    for (uint32_t index = 0; index < 4; index++) CHECK(test, requests_bench_fold_stored(&messages[index]));
    before.n_unapplied += 4;
    CHECK_EQ_MEM(test, requests_bench_book(), sizeof before, &before, sizeof before);
}

static void t_open_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, preset_counts(UINT32_MAX, 0, 0));
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_FULL);
    CHECK(test, preset_counts(FEEDBACK_CAP + 1u, 0, 0));
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_FULL);
}

static void t_comment_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, preset_counts(1, UINT32_MAX, 0));
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, "Agree"), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_COMMENTS_FULL);
    CHECK(test, preset_counts(1, FEEDBACK_COMMENTS_CAP + 1u, 0));
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, "Agree"), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_COMMENTS_FULL);
}

static void t_a_change_on_a_stored_history_count_past_the_limit_is_refused(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, NULL};
    bench_edit edit = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "abc"};
    CHECK(test, start());
    CHECK(test, preset_counts(1, 0, UINT32_MAX));
    CHECK_EQ_I64(test, bench_status_request(&change), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_CHANGES_FULL);
    CHECK_EQ_I64(test, bench_edit_request(&edit), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_CHANGES_FULL);
}

static void t_a_stored_request_count_past_the_array_reads_as_the_array(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, preset_counts(UINT32_MAX, UINT32_MAX, UINT32_MAX));
    CHECK(test, requests_get(requests_bench_book(), FEEDBACK_CAP) != NULL);
    CHECK(test, requests_get(requests_bench_book(), FEEDBACK_CAP + 1u) == NULL);
    CHECK(test, requests_get(requests_bench_book(), UINT32_MAX) == NULL);
    requests_page page = {0, 2, 0};
    uint32_t ids[2] = {0, 0};
    const requests_comment_entry *comments[2] = {NULL, NULL};
    const requests_change *changes[2] = {NULL, NULL};
    CHECK_EQ_U64(test, requests_list(requests_bench_book(), NULL, ids, &page), 2);
    page = (requests_page){0, 2, 0};
    CHECK_EQ_U64(test, requests_comments_of(requests_bench_book(), 1, comments, &page), 0);
    page = (requests_page){0, 2, 0};
    CHECK_EQ_U64(test, requests_changes(requests_bench_book(), 1, changes, &page), 0);
}

static void t_a_stored_pool_past_its_end_refuses_texts_and_hides_them(ctest_t *test) {
    requests_book *image = bench_image();
    CHECK(test, start());
    memcpy(image, requests_bench_book(), sizeof *image);
    image->body_used = UINT32_MAX;
    image->comment_used = UINT32_MAX;
    image->request[0].body_at = UINT32_MAX - 2u;
    CHECK(test, bench_preset_image());
    CHECK(test, !requests_body_complete(requests_bench_book(), 1));
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", "four"), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_FULL);
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, "four"), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of_last(), FEEDBACK_REJECT_COMMENTS_FULL);
}

static void t_a_stored_status_outside_its_range_still_gives_a_valid_fact(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, NULL};
    requests_book *image = bench_image();
    CHECK(test, start());
    memcpy(image, requests_bench_book(), sizeof *image);
    image->request[0].status = 200;
    CHECK(test, bench_preset_image());
    CHECK_EQ_I64(test, bench_status_request(&change), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_STATUS_SET));
    CHECK_EQ_U64(test, requests_bench_book()->request[0].prev_status, FEEDBACK_STATUS_NEW);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    bench_status planned = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, "soon"};
    bench_edit retitle = {BENCH_MIRA, 1, FEEDBACK_EDITS_ALL, "Warm lamps", "A longer body"};
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", "Sticks"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_comment_request(BENCH_MIRA, 2, "Seen it"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_status_request(&planned), EVTEST_OK);
    CHECK_EQ_I64(test, bench_edit_request(&retitle), EVTEST_OK);
    CHECK_EQ_I64(test, bench_open_request(0, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    memcpy(&before, requests_bench_book(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(requests_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, requests_bench_book(), sizeof before, &before, sizeof before);
}

static void t_the_session_leaves_the_expected_state(ctest_t *test) {
    CHECK(test, requests_bench_open());
    CHECK_EQ_I64(test, bench_open_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Lamps", "Dim."), EVTEST_OK);
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, "Agreed"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_comment_request(BENCH_MIRA, 1, "Thanks"), EVTEST_OK);
    CHECK_EQ_U64(test, requests_bench_book()->n_requests, 2);
    CHECK_EQ_U64(test, requests_bench_book()->n_comments, 2);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].n_comments, 2);
    CHECK_EQ_U64(test, requests_bench_book()->comment_used, 12);
    CHECK_EQ_U64(test, requests_bench_book()->body_used, 4);
}

static void t_creation_facts_applied_twice_leave_the_state_unchanged(ctest_t *test) {
    feedback_opened opened = {.request = 1, .author = BENCH_MIRA, .title_bytes = 5, .body_bytes = 4, .kind = 1};
    bench_message message = {FEEDBACK_OPENED, &opened, sizeof opened, {"Lamps", 5}, {"Dim.", 4}};
    CHECK(test, start());
    memcpy(&before, requests_bench_book(), sizeof before);
    CHECK(test, requests_bench_fold_stored(&message));
    before.n_unapplied++;
    CHECK_EQ_MEM(test, requests_bench_book(), sizeof before, &before, sizeof before);
}

static void t_every_request_ends_with_answered(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    CHECK_EQ_U64(test, requests_bench_kind(requests_bench_outputs() - 1u), FEEDBACK_ANSWERED);
    CHECK_EQ_I64(test, bench_open_request(0, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    CHECK_EQ_U64(test, requests_bench_kind(requests_bench_outputs() - 1u), FEEDBACK_ANSWERED);
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 9, "Agree"), EVTEST_OK);
    CHECK_EQ_U64(test, requests_bench_kind(requests_bench_outputs() - 1u), FEEDBACK_ANSWERED);
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, "Agree"), EVTEST_OK);
    CHECK_EQ_U64(test, requests_bench_kind(requests_bench_outputs() - 1u), FEEDBACK_ANSWERED);
}

static void t_only_one_answer_is_given_to_a_request(ctest_t *test) {
    uint32_t answers = 0;
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    for (uint32_t index = 0; index < requests_bench_outputs(); index++) {
        if (requests_bench_kind(index) == FEEDBACK_ANSWERED) answers++;
    }
    CHECK_EQ_U64(test, answers, 1);
}

static void t_the_answer_copies_the_call_whole(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    CHECK(test, bench_answered_as(1, FEEDBACK_TOOL_REQUEST_FEATURE, FEEDBACK_OUTCOME_CHANGED, 2));
    CHECK(test, !bench_answered_as(1, FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_OUTCOME_CHANGED, 2));
    CHECK_EQ_U64(test, requests_bench_time(1), bench_step_time());
}

static void t_a_step_of_one_request_leaves_the_kit_unspoiled(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", ""), EVTEST_OK);
    CHECK(test, !evtest_kit_spoiled(requests_bench_kit()));
    CHECK_EQ_U64(test, requests_bench_book()->n_requests, 2);
}

CTEST_SUITE("requests_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"open_on_a_stored_count_past_the_limit_is_refused_full", t_open_on_a_stored_count_past_the_limit_is_refused_full},
            {"comment_on_a_stored_count_past_the_limit_is_refused_full",
             t_comment_on_a_stored_count_past_the_limit_is_refused_full},
            {"a_change_on_a_stored_history_count_past_the_limit_is_refused",
             t_a_change_on_a_stored_history_count_past_the_limit_is_refused},
            {"a_stored_request_count_past_the_array_reads_as_the_array",
             t_a_stored_request_count_past_the_array_reads_as_the_array},
            {"a_stored_pool_past_its_end_refuses_texts_and_hides_them",
             t_a_stored_pool_past_its_end_refuses_texts_and_hides_them},
            {"a_stored_status_outside_its_range_still_gives_a_valid_fact",
             t_a_stored_status_outside_its_range_still_gives_a_valid_fact},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"the_session_leaves_the_expected_state", t_the_session_leaves_the_expected_state},
            {"creation_facts_applied_twice_leave_the_state_unchanged", t_creation_facts_applied_twice_leave_the_state_unchanged},
            {"every_request_ends_with_answered", t_every_request_ends_with_answered},
            {"only_one_answer_is_given_to_a_request", t_only_one_answer_is_given_to_a_request},
            {"the_answer_copies_the_call_whole", t_the_answer_copies_the_call_whole},
            {"a_step_of_one_request_leaves_the_kit_unspoiled", t_a_step_of_one_request_leaves_the_kit_unspoiled})
